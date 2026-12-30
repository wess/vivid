#if defined(_WIN32)
#include "d3d.h"

const char *vivid_backend(void) { return "Direct3D 12"; }

bool vv_d3d_check(HRESULT hr, const char *what) {
    if (SUCCEEDED(hr)) return true;
    fprintf(stderr, "Direct3D %s: 0x%08lx\n", what, (unsigned long)hr);
    return false;
}

static bool device(D3d *d, PFN_D3D12_CREATE_DEVICE create) {
    if (SUCCEEDED(create(NULL, D3D_FEATURE_LEVEL_11_0, &IID_ID3D12Device, (void **)&d->device))) return true;
    IDXGIAdapter *warp = NULL;
    HRESULT hr = IDXGIFactory4_EnumWarpAdapter(d->factory, &IID_IDXGIAdapter, (void **)&warp);
    if (SUCCEEDED(hr))
        hr = create((IUnknown *)warp, D3D_FEATURE_LEVEL_11_0, &IID_ID3D12Device, (void **)&d->device);
    RELEASE(IDXGIAdapter, warp);
    d->software = true;
    return vv_d3d_check(hr, "device");
}

bool vv_d3d_open(D3d *d) {
    typedef HRESULT (WINAPI *Factory)(UINT, REFIID, void **);
    const Factory factory = WIN_LOAD(Factory, L"dxgi.dll", "CreateDXGIFactory2");
    const PFN_D3D12_CREATE_DEVICE create = WIN_LOAD(PFN_D3D12_CREATE_DEVICE,
        L"d3d12.dll", "D3D12CreateDevice");
    if (!factory || !create) { fputs("Vivid needs Direct3D 12\n", stderr); return false; }
    if (!vv_d3d_check(factory(0, &IID_IDXGIFactory4, (void **)&d->factory), "factory") || !device(d, create))
        return false;
    const D3D12_COMMAND_QUEUE_DESC queue = {.Type = D3D12_COMMAND_LIST_TYPE_DIRECT};
    d->view_step = ID3D12Device_GetDescriptorHandleIncrementSize(d->device,
        D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    d->target_step = ID3D12Device_GetDescriptorHandleIncrementSize(d->device, D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    d->event = CreateEventW(NULL, FALSE, FALSE, NULL);
    return d->event &&
        vv_d3d_check(ID3D12Device_CreateCommandQueue(d->device, &queue, &IID_ID3D12CommandQueue,
        (void **)&d->queue), "queue") &&
        vv_d3d_check(ID3D12Device_CreateFence(d->device, 0, D3D12_FENCE_FLAG_NONE, &IID_ID3D12Fence,
        (void **)&d->fence), "fence") && vv_d3d_pipeline(d);
}

void vv_d3d_close(D3d *d) {
    if (d->fence) vv_d3d_idle(d);
    for (unsigned i = 0; i < d->count; ++i) RELEASE(ID3D12Resource, d->textures[i].texture);
    free(d->textures);
    RELEASE(ID3D12DescriptorHeap, d->views);
    RELEASE(ID3D12PipelineState, d->pipeline);
    RELEASE(ID3D12RootSignature, d->signature);
    RELEASE(ID3D12Fence, d->fence);
    RELEASE(ID3D12CommandQueue, d->queue);
    RELEASE(ID3D12Device, d->device);
    RELEASE(IDXGIFactory4, d->factory);
    if (d->event) CloseHandle(d->event);
    *d = (D3d){0};
}

static bool d3d_wait(D3d *d, uint64_t fence) {
    for (unsigned tries = 0; tries < 10; ++tries) {
        const uint64_t done = ID3D12Fence_GetCompletedValue(d->fence);
        if (done == UINT64_MAX) return false;
        if (done >= fence) return true;
        if (FAILED(ID3D12Fence_SetEventOnCompletion(d->fence, fence, d->event))) return false;
        WaitForSingleObject(d->event, 1000);
    }
    return false;
}

bool vv_d3d_idle(D3d *d) { return d3d_wait(d, d->submitted); }

static void encode(const D3d *d, const D3dSurface *s, const D3dFrame *f, const Vivid *ui, unsigned target) {
    ID3D12GraphicsCommandList *list = s->list;
    D3D12_CPU_DESCRIPTOR_HANDLE view = ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(s->targets);
    view.ptr += (size_t)target * d->target_step;
    const float a = s->layer && ui->app.backdrop != VV_BACKDROP_OPAQUE ? ui->app.clear.a : 1;
    const float clear[4] = {ui->app.clear.r * a, ui->app.clear.g * a, ui->app.clear.b * a, a};
    const float size[2] = {ui->width, ui->height};
    const D3D12_VIEWPORT port = {.Width = (float)s->width, .Height = (float)s->height, .MaxDepth = 1};
    const D3D12_RECT all = {0, 0, (LONG)s->width, (LONG)s->height};
    ID3D12GraphicsCommandList_OMSetRenderTargets(list, 1, &view, FALSE, NULL);
    ID3D12GraphicsCommandList_ClearRenderTargetView(list, view, clear, 0, NULL);
    if (!ui->instance_count || !d->views) return;
    const D3D12_VERTEX_BUFFER_VIEW items = {ID3D12Resource_GetGPUVirtualAddress(f->upload),
        ui->instance_count * (UINT)sizeof(VvInstance), sizeof(VvInstance)};
    const D3D12_GPU_DESCRIPTOR_HANDLE first =
        ID3D12DescriptorHeap_GetGPUDescriptorHandleForHeapStart(d->views);
    ID3D12DescriptorHeap *heap = d->views;
    ID3D12GraphicsCommandList_SetDescriptorHeaps(list, 1, &heap);
    ID3D12GraphicsCommandList_SetGraphicsRootSignature(list, d->signature);
    ID3D12GraphicsCommandList_SetPipelineState(list, d->pipeline);
    ID3D12GraphicsCommandList_SetGraphicsRoot32BitConstants(list, 0, 2, size, 0);
    ID3D12GraphicsCommandList_SetGraphicsRootDescriptorTable(list, 1, first);
    ID3D12GraphicsCommandList_RSSetViewports(list, 1, &port);
    ID3D12GraphicsCommandList_RSSetScissorRects(list, 1, &all);
    ID3D12GraphicsCommandList_IASetPrimitiveTopology(list, D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    ID3D12GraphicsCommandList_IASetVertexBuffers(list, 0, 1, &items);
    for (unsigned i = 0; i < ui->batch_count; ++i) {
        const VvBatch b = ui->batches[i];
        D3D12_GPU_DESCRIPTOR_HANDLE at = first;
        if (b.texture < d->count && d->textures[b.texture].shown)
            at.ptr += (uint64_t)b.texture * d->view_step;
        ID3D12GraphicsCommandList_SetGraphicsRootDescriptorTable(list, 2, at);
        ID3D12GraphicsCommandList_DrawInstanced(list, 4, b.count, 0, b.first);
    }
}

int vv_d3d_draw(D3d *d, D3dSurface *s, VvHub *hub, const Vivid *ui, unsigned w, unsigned h) {
    if (s->occluded) {
        if (IDXGISwapChain3_Present(s->chain, 0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED) return 0;
        s->occluded = false;
    }
    D3dFrame *f = &s->frames[s->index % D3D_FRAMES];
    const size_t bytes = ui->instance_count * sizeof(VvInstance);
    size_t rows = 0;
    if (!vv_d3d_surface_size(d, s, w, h) || !d3d_wait(d, f->fence) || !vv_d3d_prepare(d, hub, &rows) ||
            !vv_d3d_buffer(d, f, bytes + (rows ? D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT + rows : 0)) ||
            !vv_d3d_check(ID3D12CommandAllocator_Reset(f->allocator), "allocator") ||
            !vv_d3d_check(ID3D12GraphicsCommandList_Reset(s->list, f->allocator, NULL), "command list"))
        return -1;
    if (bytes) memcpy(f->mapped, ui->instances, bytes);
    vv_d3d_upload(d, hub, f, bytes, s->list);
    const unsigned target = IDXGISwapChain3_GetCurrentBackBufferIndex(s->chain);
    D3D12_RESOURCE_BARRIER turn = vv_d3d_barrier(s->buffers[target], D3D12_RESOURCE_STATE_PRESENT,
        D3D12_RESOURCE_STATE_RENDER_TARGET);
    ID3D12GraphicsCommandList_ResourceBarrier(s->list, 1, &turn);
    encode(d, s, f, ui, target);
    turn = vv_d3d_barrier(s->buffers[target], D3D12_RESOURCE_STATE_RENDER_TARGET,
        D3D12_RESOURCE_STATE_PRESENT);
    ID3D12GraphicsCommandList_ResourceBarrier(s->list, 1, &turn);
    if (!vv_d3d_check(ID3D12GraphicsCommandList_Close(s->list), "commands")) return -1;
    ID3D12CommandList *list = (ID3D12CommandList *)s->list;
    ID3D12CommandQueue_ExecuteCommandLists(d->queue, 1, &list);
    const HRESULT hr = IDXGISwapChain3_Present(s->chain, 1, 0);
    f->fence = ++d->submitted;
    if (!vv_d3d_check(ID3D12CommandQueue_Signal(d->queue, d->fence, f->fence), "signal") ||
            !vv_d3d_check(hr, "present")) return -1;
    s->index++;
    s->idle = false;
    s->occluded = hr == DXGI_STATUS_OCCLUDED;
    return !s->occluded;
}
#else
typedef int vivid_d3d_unused;
#endif
