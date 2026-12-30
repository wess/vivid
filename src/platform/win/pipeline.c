#if defined(_WIN32)
#include "../../gpu/d3d.h"
#include "../../gpu/hlsl.h"

#include <d3dcompiler.h>
#include <stddef.h>

static ID3DBlob *compile(const char *entry, const char *target) {
    const pD3DCompile build = WIN_LOAD(pD3DCompile, L"d3dcompiler_47.dll", "D3DCompile");
    ID3DBlob *code = NULL, *errors = NULL;
    if (!build) { fputs("Cannot load d3dcompiler_47.dll\n", stderr); return NULL; }
    const HRESULT hr = build(vv_hlsl, sizeof(vv_hlsl) - 1, "vivid", NULL, NULL, entry, target,
                             D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors);
    if (FAILED(hr) && errors) fprintf(stderr, "%.*s\n", (int)ID3D10Blob_GetBufferSize(errors),
                                      (const char *)ID3D10Blob_GetBufferPointer(errors));
    if (!vv_d3d_check(hr, "shader")) RELEASE(ID3D10Blob, code);
    RELEASE(ID3D10Blob, errors);
    return code;
}

static bool signature(D3d *d) {
    const PFN_D3D12_SERIALIZE_ROOT_SIGNATURE serialize =
        WIN_LOAD(PFN_D3D12_SERIALIZE_ROOT_SIGNATURE, L"d3d12.dll", "D3D12SerializeRootSignature");
    if (!serialize) return false;
    D3D12_DESCRIPTOR_RANGE ranges[2];
    D3D12_ROOT_PARAMETER parameters[3] = {{.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS,
        .Constants = {.Num32BitValues = 2}, .ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX}};
    for (unsigned i = 0; i < 2; ++i) {
        ranges[i] = (D3D12_DESCRIPTOR_RANGE){.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV,
            .NumDescriptors = 1, .BaseShaderRegister = i};
        parameters[i + 1] = (D3D12_ROOT_PARAMETER){.ParameterType =
            D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE, .DescriptorTable = {1, &ranges[i]},
            .ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL};
    }
    const D3D12_STATIC_SAMPLER_DESC sampler = {.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR,
        .AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP, .AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
        .AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP, .ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER,
        .MaxLOD = D3D12_FLOAT32_MAX, .ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL};
    const D3D12_ROOT_SIGNATURE_DESC desc = {3, parameters, 1, &sampler,
        D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT};
    ID3DBlob *code = NULL, *errors = NULL;
    HRESULT hr = serialize(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &code, &errors);
    if (SUCCEEDED(hr)) hr = ID3D12Device_CreateRootSignature(d->device, 0, ID3D10Blob_GetBufferPointer(code),
        ID3D10Blob_GetBufferSize(code), &IID_ID3D12RootSignature, (void **)&d->signature);
    RELEASE(ID3D10Blob, code);
    RELEASE(ID3D10Blob, errors);
    return vv_d3d_check(hr, "root signature");
}

bool vv_d3d_pipeline(D3d *d) {
#define VECTOR(i, name) {"VIVID", i, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(VvInstance, name), D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1},
#define PACKED(i, name) {"VIVID", i, DXGI_FORMAT_R8G8B8A8_UNORM, 0, offsetof(VvInstance, name), D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1},
#define SINGLE(i, name) {"VIVID", i, DXGI_FORMAT_R32_FLOAT, 0, offsetof(VvInstance, name), D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1},
    static const D3D12_INPUT_ELEMENT_DESC layout[] =
        {VV_VECTORS(VECTOR) VV_PACKED(PACKED) VV_SINGLES(SINGLE)};
#undef SINGLE
#undef PACKED
#undef VECTOR
    ID3DBlob *vertex = signature(d) ? compile("vividvertex", "vs_5_0") : NULL;
    ID3DBlob *pixel = vertex ? compile("vividfragment", "ps_5_0") : NULL;
    bool ok = pixel != NULL;
    if (ok) {
        const D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = {
            .pRootSignature = d->signature, .VS = {ID3D10Blob_GetBufferPointer(vertex),
                ID3D10Blob_GetBufferSize(vertex)}, .PS = {ID3D10Blob_GetBufferPointer(pixel),
                ID3D10Blob_GetBufferSize(pixel)}, .BlendState.RenderTarget[0] = {.BlendEnable = TRUE,
                .SrcBlend = D3D12_BLEND_ONE, .DestBlend = D3D12_BLEND_INV_SRC_ALPHA,
                .BlendOp = D3D12_BLEND_OP_ADD, .SrcBlendAlpha = D3D12_BLEND_ONE,
                .DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA, .BlendOpAlpha = D3D12_BLEND_OP_ADD,
                .LogicOp = D3D12_LOGIC_OP_NOOP, .RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL},
                .SampleMask = UINT_MAX, .RasterizerState = {.FillMode = D3D12_FILL_MODE_SOLID,
                .CullMode = D3D12_CULL_MODE_NONE, .DepthClipEnable = TRUE}, .InputLayout = {layout,
                sizeof(layout) / sizeof(*layout)},
                .PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE, .NumRenderTargets = 1,
                .RTVFormats[0] = DXGI_FORMAT_B8G8R8A8_UNORM, .SampleDesc.Count = 1};
        ok = vv_d3d_check(ID3D12Device_CreateGraphicsPipelineState(d->device, &desc, &IID_ID3D12PipelineState,
                                                                   (void **)&d->pipeline), "pipeline");
    }
    RELEASE(ID3D10Blob, vertex);
    RELEASE(ID3D10Blob, pixel);
    return ok;
}
#else
typedef int vivid_pipeline_unused;
#endif
