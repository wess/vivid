#if defined(_WIN32)
#define COBJMACROS
#define WIDL_C_INLINE_WRAPPERS
#include "d3d.h"
#include "hlsl.h"

#include <d3d12.h>
#include <d3dcompiler.h>
#include <dxgi1_4.h>

enum { BACK_BUFFERS = 2 };
struct VvD3d {
    HWND hwnd;
    IDXGIFactory4 *factory;
    IDXGISwapChain3 *swap;
    ID3D12Device *device;
    ID3D12CommandQueue *queue;
    ID3D12CommandAllocator *allocator;
    ID3D12GraphicsCommandList *list;
    ID3D12DescriptorHeap *rtv, *srv;
    ID3D12Resource *buffers[BACK_BUFFERS], *upload, *texture;
    ID3D12RootSignature *root;
    ID3D12PipelineState *pipeline;
    ID3D12Fence *fence;
    HANDLE signal;
    UINT stride;
    unsigned width, height;
    uint64_t submitted, revision, texture_offset;
    uint8_t *mapped;
    bool warp;
};

#define DROP(name, object) do { if (object) { name##_Release(object); (object) = NULL; } } while (0)
#define VV_D3D(call) do { HRESULT status = (call); if (FAILED(status)) { \
    fprintf(stderr, "%s failed (0x%08lx)\n", #call, (unsigned long)status); return false; } } while (0)

static bool sync_gpu(VvD3d *d) {
    if (!d->submitted || !d->fence) return true;
    UINT64 done = ID3D12Fence_GetCompletedValue(d->fence);
    if (done == UINT64_MAX) return false;
    if (done >= d->submitted) return true;
    if (FAILED(ID3D12Fence_SetEventOnCompletion(d->fence, d->submitted, d->signal))) return false;
    return WaitForSingleObject(d->signal, 10000) == WAIT_OBJECT_0 &&
           ID3D12Fence_GetCompletedValue(d->fence) != UINT64_MAX;
}

static void buffers_close(VvD3d *d) {
    for (unsigned i = 0; i < BACK_BUFFERS; ++i) DROP(ID3D12Resource, d->buffers[i]);
}

void vv_d3d_close(VvD3d *d) {
    if (!d) return;
    sync_gpu(d);
    buffers_close(d);
    if (d->mapped) ID3D12Resource_Unmap(d->upload, 0, NULL);
    DROP(ID3D12Resource, d->upload);
    DROP(ID3D12Resource, d->texture);
    DROP(ID3D12PipelineState, d->pipeline);
    DROP(ID3D12RootSignature, d->root);
    DROP(ID3D12DescriptorHeap, d->rtv);
    DROP(ID3D12DescriptorHeap, d->srv);
    DROP(ID3D12GraphicsCommandList, d->list);
    DROP(ID3D12CommandAllocator, d->allocator);
    DROP(IDXGISwapChain3, d->swap);
    DROP(ID3D12CommandQueue, d->queue);
    DROP(ID3D12Fence, d->fence);
    DROP(ID3D12Device, d->device);
    DROP(IDXGIFactory4, d->factory);
    if (d->signal) CloseHandle(d->signal);
    free(d);
}

static bool swap(VvD3d *d, unsigned w, unsigned h) {
    if (d->swap) {
        if (!sync_gpu(d)) return false;
        buffers_close(d);
        VV_D3D(IDXGISwapChain3_ResizeBuffers(d->swap, BACK_BUFFERS, w, h, DXGI_FORMAT_R8G8B8A8_UNORM, 0));
    } else {
        IDXGISwapChain1 *initial = NULL;
        DXGI_SWAP_CHAIN_DESC1 desc = {.Width = w, .Height = h, .Format = DXGI_FORMAT_R8G8B8A8_UNORM,
            .SampleDesc = {1, 0}, .BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT,
            .BufferCount = BACK_BUFFERS, .SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD};
        VV_D3D(IDXGIFactory4_CreateSwapChainForHwnd(d->factory, (IUnknown *)d->queue, d->hwnd, &desc,
                                                   NULL, NULL, &initial));
        HRESULT hr = IDXGISwapChain1_QueryInterface(initial, &IID_IDXGISwapChain3, (void **)&d->swap);
        IDXGISwapChain1_Release(initial);
        VV_D3D(hr);
        IDXGIFactory4_MakeWindowAssociation(d->factory, d->hwnd, DXGI_MWA_NO_ALT_ENTER);
    }
    D3D12_CPU_DESCRIPTOR_HANDLE handle = ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(d->rtv);
    for (unsigned i = 0; i < BACK_BUFFERS; ++i) {
        VV_D3D(IDXGISwapChain3_GetBuffer(d->swap, i, &IID_ID3D12Resource, (void **)&d->buffers[i]));
        ID3D12Device_CreateRenderTargetView(d->device, d->buffers[i], NULL, handle);
        handle.ptr += d->stride;
    }
    d->width = w; d->height = h;
    return true;
}

static bool resources(VvD3d *d, unsigned capacity) {
    D3D12_COMMAND_QUEUE_DESC queue = {.Type = D3D12_COMMAND_LIST_TYPE_DIRECT};
    VV_D3D(ID3D12Device_CreateCommandQueue(d->device, &queue, &IID_ID3D12CommandQueue, (void **)&d->queue));
    VV_D3D(ID3D12Device_CreateCommandAllocator(d->device, D3D12_COMMAND_LIST_TYPE_DIRECT,
                                              &IID_ID3D12CommandAllocator, (void **)&d->allocator));
    VV_D3D(ID3D12Device_CreateCommandList(d->device, 0, D3D12_COMMAND_LIST_TYPE_DIRECT, d->allocator,
                                         NULL, &IID_ID3D12GraphicsCommandList, (void **)&d->list));
    VV_D3D(ID3D12GraphicsCommandList_Close(d->list));
    VV_D3D(ID3D12Device_CreateFence(d->device, 0, D3D12_FENCE_FLAG_NONE, &IID_ID3D12Fence, (void **)&d->fence));
    d->signal = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!d->signal) return false;
    D3D12_DESCRIPTOR_HEAP_DESC heap = {.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV, .NumDescriptors = BACK_BUFFERS};
    VV_D3D(ID3D12Device_CreateDescriptorHeap(d->device, &heap, &IID_ID3D12DescriptorHeap, (void **)&d->rtv));
    d->stride = ID3D12Device_GetDescriptorHandleIncrementSize(d->device, heap.Type);
    heap = (D3D12_DESCRIPTOR_HEAP_DESC){.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,
        .NumDescriptors = 1, .Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE};
    VV_D3D(ID3D12Device_CreateDescriptorHeap(d->device, &heap, &IID_ID3D12DescriptorHeap, (void **)&d->srv));
    d->texture_offset = (capacity * sizeof(VvInstance) + 511) & ~UINT64_C(511);
    D3D12_HEAP_PROPERTIES memory = {.Type = D3D12_HEAP_TYPE_UPLOAD, .CreationNodeMask = 1, .VisibleNodeMask = 1};
    D3D12_RESOURCE_DESC resource = {.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER,
        .Width = d->texture_offset + VV_ATLAS_BYTES, .Height = 1, .DepthOrArraySize = 1,
        .MipLevels = 1, .SampleDesc = {1, 0}, .Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR};
    VV_D3D(ID3D12Device_CreateCommittedResource(d->device, &memory, D3D12_HEAP_FLAG_NONE, &resource,
        D3D12_RESOURCE_STATE_GENERIC_READ, NULL, &IID_ID3D12Resource, (void **)&d->upload));
    D3D12_RANGE read = {0, 0};
    void *mapped = NULL;
    VV_D3D(ID3D12Resource_Map(d->upload, 0, &read, &mapped));
    d->mapped = mapped;
    memory.Type = D3D12_HEAP_TYPE_DEFAULT;
    resource = (D3D12_RESOURCE_DESC){.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D,
        .Width = VV_ATLAS, .Height = VV_ATLAS, .DepthOrArraySize = 1, .MipLevels = 1,
        .Format = DXGI_FORMAT_R8G8B8A8_UNORM, .SampleDesc = {1, 0}};
    VV_D3D(ID3D12Device_CreateCommittedResource(d->device, &memory, D3D12_HEAP_FLAG_NONE, &resource,
        D3D12_RESOURCE_STATE_COPY_DEST, NULL, &IID_ID3D12Resource, (void **)&d->texture));
    D3D12_SHADER_RESOURCE_VIEW_DESC srv = {.Format = DXGI_FORMAT_R8G8B8A8_UNORM,
        .ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D, .Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
        .Texture2D = {.MipLevels = 1}};
    ID3D12Device_CreateShaderResourceView(d->device, d->texture, &srv,
        ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(d->srv));
    return true;
}

static void shader_error(ID3DBlob *error) {
    if (error) {
        fprintf(stderr, "%.*s\n", (int)ID3D10Blob_GetBufferSize(error),
                (const char *)ID3D10Blob_GetBufferPointer(error));
        ID3D10Blob_Release(error);
    }
}

static bool root(VvD3d *d) {
    D3D12_DESCRIPTOR_RANGE texture = {.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV, .NumDescriptors = 1};
    D3D12_ROOT_PARAMETER params[] = {
        {.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS,
         .Constants = {.Num32BitValues = 2}, .ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX},
        {.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE,
         .DescriptorTable = {1, &texture}, .ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL}};
    D3D12_STATIC_SAMPLER_DESC sampler = {.Filter = D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT,
        .AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP, .AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
        .AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP, .MaxAnisotropy = 1,
        .ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS, .ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL};
    D3D12_ROOT_SIGNATURE_DESC desc = {.NumParameters = 2, .pParameters = params, .NumStaticSamplers = 1,
        .pStaticSamplers = &sampler, .Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT};
    ID3DBlob *signature = NULL, *error = NULL;
    HRESULT result = D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &signature, &error);
    shader_error(error);
    if (FAILED(result)) return false;
    result = ID3D12Device_CreateRootSignature(d->device, 0, ID3D10Blob_GetBufferPointer(signature),
        ID3D10Blob_GetBufferSize(signature), &IID_ID3D12RootSignature, (void **)&d->root);
    ID3D10Blob_Release(signature);
    return SUCCEEDED(result);
}

static bool shader(const char *entry, const char *target, ID3DBlob **out) {
    ID3DBlob *error = NULL;
    const HRESULT hr = D3DCompile(vv_hlsl, sizeof(vv_hlsl) - 1, "vivid", NULL, NULL, entry, target,
                                  D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, out, &error);
    shader_error(error);
    return SUCCEEDED(hr);
}

static bool pipeline(VvD3d *d) {
    if (!root(d)) return false;
    ID3DBlob *vs = NULL, *ps = NULL;
    bool compiled = shader("vividvertex", "vs_5_0", &vs) && shader("vividfragment", "ps_5_0", &ps);
    HRESULT result = E_FAIL;
    if (compiled) {
#define VV_D3D_ATTR(index, member) {"VIVID", index, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, \
                                   offsetof(VvInstance, member), D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1},
        D3D12_INPUT_ELEMENT_DESC inputs[] = {VV_ATTRIBUTES(VV_D3D_ATTR)};
#undef VV_D3D_ATTR
        D3D12_GRAPHICS_PIPELINE_STATE_DESC state = {.pRootSignature = d->root,
            .VS = {ID3D10Blob_GetBufferPointer(vs), ID3D10Blob_GetBufferSize(vs)},
            .PS = {ID3D10Blob_GetBufferPointer(ps), ID3D10Blob_GetBufferSize(ps)},
            .BlendState.RenderTarget[0] = {.BlendEnable = TRUE, .SrcBlend = D3D12_BLEND_SRC_ALPHA,
                .DestBlend = D3D12_BLEND_INV_SRC_ALPHA, .BlendOp = D3D12_BLEND_OP_ADD,
                .SrcBlendAlpha = D3D12_BLEND_ONE, .DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA,
                .BlendOpAlpha = D3D12_BLEND_OP_ADD, .LogicOp = D3D12_LOGIC_OP_NOOP,
                .RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL},
            .SampleMask = UINT_MAX,
            .RasterizerState = {.FillMode = D3D12_FILL_MODE_SOLID, .CullMode = D3D12_CULL_MODE_NONE,
                                .DepthClipEnable = TRUE},
            .DepthStencilState = {.DepthFunc = D3D12_COMPARISON_FUNC_ALWAYS,
                .FrontFace = {D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP,
                              D3D12_COMPARISON_FUNC_ALWAYS},
                .BackFace = {D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP, D3D12_STENCIL_OP_KEEP,
                             D3D12_COMPARISON_FUNC_ALWAYS}},
            .InputLayout = {inputs, sizeof(inputs) / sizeof(*inputs)},
            .PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE, .NumRenderTargets = 1,
            .RTVFormats = {DXGI_FORMAT_R8G8B8A8_UNORM}, .SampleDesc = {1, 0}};
        result = ID3D12Device_CreateGraphicsPipelineState(d->device, &state, &IID_ID3D12PipelineState,
                                                          (void **)&d->pipeline);
    }
    DROP(ID3D10Blob, ps);
    DROP(ID3D10Blob, vs);
    if (compiled) VV_D3D(result);
    return compiled;
}

VvD3d *vv_d3d_open(HWND hwnd, unsigned capacity) {
    VvD3d *d = calloc(1, sizeof(*d));
    if (!d) return NULL;
    d->hwnd = hwnd;
    IDXGIAdapter *warp = NULL;
    HRESULT status = CreateDXGIFactory1(&IID_IDXGIFactory4, (void **)&d->factory);
    if (SUCCEEDED(status)) {
        status = D3D12CreateDevice(NULL, D3D_FEATURE_LEVEL_11_0, &IID_ID3D12Device, (void **)&d->device);
        if (FAILED(status) && SUCCEEDED(IDXGIFactory4_EnumWarpAdapter(d->factory, &IID_IDXGIAdapter, (void **)&warp))) {
            status = D3D12CreateDevice((IUnknown *)warp, D3D_FEATURE_LEVEL_11_0, &IID_ID3D12Device,
                                      (void **)&d->device);
            d->warp = SUCCEEDED(status);
        }
    }
    DROP(IDXGIAdapter, warp);
    if (FAILED(status) || !resources(d, capacity) || !pipeline(d)) {
        vv_d3d_close(d);
        return NULL;
    }
    return d;
}

bool vv_d3d_software(const VvD3d *d) { return d->warp; }

static void transition(VvD3d *d, ID3D12Resource *texture,
                       D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
    D3D12_RESOURCE_BARRIER barrier = {.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
        .Transition = {texture, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, before, after}};
    ID3D12GraphicsCommandList_ResourceBarrier(d->list, 1, &barrier);
}

static void update_atlas(VvD3d *d, const Vivid *ui) {
    unsigned first;
    const unsigned rows = vv_atlas_rows(ui, d->revision, &first);
    if (!rows) return;
    if (d->revision)
        transition(d, d->texture, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
    memcpy(d->mapped + d->texture_offset, ui->atlas + first * VV_ATLAS * 4, rows * VV_ATLAS * 4);
    D3D12_TEXTURE_COPY_LOCATION src = {.pResource = d->upload, .Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT,
        .PlacedFootprint = {d->texture_offset, {DXGI_FORMAT_R8G8B8A8_UNORM, VV_ATLAS, rows, 1, VV_ATLAS * 4}}};
    D3D12_TEXTURE_COPY_LOCATION dst = {.pResource = d->texture, .Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
    ID3D12GraphicsCommandList_CopyTextureRegion(d->list, &dst, 0, first, 0, &src, NULL);
    transition(d, d->texture, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    d->revision = ui->atlas_revision;
}

int vv_d3d_draw(VvD3d *d, const Vivid *ui, unsigned w, unsigned h) {
    if (!sync_gpu(d)) return -1;
    if ((!d->swap || d->width != w || d->height != h) && !swap(d, w, h)) return -1;
    if (FAILED(ID3D12CommandAllocator_Reset(d->allocator)) ||
        FAILED(ID3D12GraphicsCommandList_Reset(d->list, d->allocator, d->pipeline))) return -1;
    if (d->revision != ui->atlas_revision) update_atlas(d, ui);
    memcpy(d->mapped, ui->instances, ui->instance_count * sizeof(VvInstance));
    UINT index = IDXGISwapChain3_GetCurrentBackBufferIndex(d->swap);
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(d->rtv);
    rtv.ptr += index * d->stride;
    transition(d, d->buffers[index], D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
    const float clear[] = {ui->app.clear.r, ui->app.clear.g, ui->app.clear.b, 1};
    ID3D12GraphicsCommandList_ClearRenderTargetView(d->list, rtv, clear, 0, NULL);
    ID3D12GraphicsCommandList_OMSetRenderTargets(d->list, 1, &rtv, FALSE, NULL);
    D3D12_VIEWPORT viewport = {0, 0, (float)w, (float)h, 0, 1};
    D3D12_RECT scissor = {0, 0, (LONG)w, (LONG)h};
    ID3D12GraphicsCommandList_RSSetViewports(d->list, 1, &viewport);
    ID3D12GraphicsCommandList_RSSetScissorRects(d->list, 1, &scissor);
    ID3D12GraphicsCommandList_SetGraphicsRootSignature(d->list, d->root);
    ID3D12GraphicsCommandList_SetDescriptorHeaps(d->list, 1, &d->srv);
    ID3D12GraphicsCommandList_SetGraphicsRootDescriptorTable(d->list, 1,
                    ID3D12DescriptorHeap_GetGPUDescriptorHandleForHeapStart(d->srv));
    const float size[] = {ui->width, ui->height};
    ID3D12GraphicsCommandList_SetGraphicsRoot32BitConstants(d->list, 0, 2, size, 0);
    D3D12_VERTEX_BUFFER_VIEW vertices = {ID3D12Resource_GetGPUVirtualAddress(d->upload),
                                         ui->instance_count * sizeof(VvInstance), sizeof(VvInstance)};
    ID3D12GraphicsCommandList_IASetVertexBuffers(d->list, 0, 1, &vertices);
    ID3D12GraphicsCommandList_IASetPrimitiveTopology(d->list, D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    if (ui->instance_count) ID3D12GraphicsCommandList_DrawInstanced(d->list, 4, ui->instance_count, 0, 0);
    transition(d, d->buffers[index], D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
    if (FAILED(ID3D12GraphicsCommandList_Close(d->list))) return -1;
    ID3D12CommandList *lists[] = {(ID3D12CommandList *)d->list};
    ID3D12CommandQueue_ExecuteCommandLists(d->queue, 1, lists);
    HRESULT present = IDXGISwapChain3_Present(d->swap, 1, 0);
    if (FAILED(ID3D12CommandQueue_Signal(d->queue, d->fence, d->submitted + 1))) return -1;
    d->submitted++;
    if (present == DXGI_STATUS_OCCLUDED) return 0;
    return FAILED(present) ? -1 : 1;
}
#else
typedef int vivid_d3d_unused;
#endif
