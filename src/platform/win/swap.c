#if defined(_WIN32)
#include "../../gpu/d3d.h"

DEFINE_GUID(composition_device, 0xc37ea93a, 0xe7aa, 0x450d, 0xb1, 0x6f, 0x97, 0x46, 0xcb, 0x04, 0x07, 0xf3);
enum { TARGET_ROOT = 3, DEVICE_COMMIT = 3, DEVICE_TARGET = 6, DEVICE_VISUAL = 7, VISUAL_CONTENT = 15 };
typedef struct { void (**methods)(void); } Object;
#define CALL(object, method, types, ...) \
    (((HRESULT (STDMETHODCALLTYPE *) types)(object)->methods[method])((object), __VA_ARGS__))

struct D3dLayer { Object *device, *target, *visual; };

static void release(Object *o) { if (o) IUnknown_Release((IUnknown *)o); }

static void layer_close(D3dLayer *l) {
    if (!l) return;
    release(l->visual);
    release(l->target);
    release(l->device);
    free(l);
}

static D3dLayer *layer_open(HWND hwnd, IUnknown *chain) {
    typedef HRESULT (WINAPI *Create)(IUnknown *, REFIID, void **);
    const Create create = WIN_LOAD(Create, L"dcomp.dll", "DCompositionCreateDevice");
    D3dLayer *l = create ? calloc(1, sizeof(*l)) : NULL;
    if (l && SUCCEEDED(create(NULL, &composition_device, (void **)&l->device)) &&
        SUCCEEDED(CALL(l->device, DEVICE_TARGET, (Object *, HWND, BOOL, Object **), hwnd, FALSE,
        &l->target)) && SUCCEEDED(CALL(l->device, DEVICE_VISUAL, (Object *, Object **), &l->visual)) &&
        SUCCEEDED(CALL(l->visual, VISUAL_CONTENT, (Object *, IUnknown *), chain)) &&
        SUCCEEDED(CALL(l->target, TARGET_ROOT, (Object *, Object *), l->visual)) &&
        SUCCEEDED(((HRESULT (STDMETHODCALLTYPE *)(Object *))l->device->methods[DEVICE_COMMIT])(l->device)))
        return l;
    layer_close(l);
    return NULL;
}

static HRESULT chain(D3d *d, D3dSurface *s, bool transparent) {
    const DXGI_SWAP_CHAIN_DESC1 desc = {.Width = s->width, .Height = s->height,
        .Format = DXGI_FORMAT_B8G8R8A8_UNORM, .SampleDesc.Count = 1,
        .BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT, .BufferCount = D3D_BUFFERS,
        .Scaling = transparent ? DXGI_SCALING_STRETCH : DXGI_SCALING_NONE,
        .SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD,
        .AlphaMode = transparent ? DXGI_ALPHA_MODE_PREMULTIPLIED : DXGI_ALPHA_MODE_IGNORE,
        .Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT};
    IUnknown *queue = (IUnknown *)d->queue;
    IDXGISwapChain1 *first = NULL;
    HRESULT hr = transparent ? IDXGIFactory4_CreateSwapChainForComposition(d->factory,
        queue, &desc, NULL, &first)
                             : IDXGIFactory4_CreateSwapChainForHwnd(d->factory, queue, s->hwnd,
                                 &desc, NULL, NULL, &first);
    if (SUCCEEDED(hr)) hr = IDXGISwapChain1_QueryInterface(first, &IID_IDXGISwapChain3, (void **)&s->chain);
    RELEASE(IDXGISwapChain1, first);
    if (SUCCEEDED(hr) && transparent && !(s->layer = layer_open(s->hwnd, (IUnknown *)s->chain))) {
        RELEASE(IDXGISwapChain3, s->chain);
        hr = E_NOINTERFACE;
    }
    return hr;
}

static bool buffers(D3d *d, D3dSurface *s) {
    D3D12_CPU_DESCRIPTOR_HANDLE at = ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(s->targets);
    for (unsigned i = 0; i < D3D_BUFFERS; ++i, at.ptr += d->target_step) {
        if (!vv_d3d_check(IDXGISwapChain3_GetBuffer(s->chain, i, &IID_ID3D12Resource,
                (void **)&s->buffers[i]), "buffer")) return false;
        ID3D12Device_CreateRenderTargetView(d->device, s->buffers[i], NULL, at);
    }
    return true;
}

static bool commands(D3d *d, D3dSurface *s) {
    for (unsigned i = 0; i < D3D_FRAMES; ++i)
        if (!vv_d3d_check(ID3D12Device_CreateCommandAllocator(d->device, D3D12_COMMAND_LIST_TYPE_DIRECT,
                &IID_ID3D12CommandAllocator, (void **)&s->frames[i].allocator), "allocator")) return false;
    return vv_d3d_check(ID3D12Device_CreateCommandList(d->device, 0, D3D12_COMMAND_LIST_TYPE_DIRECT,
        s->frames[0].allocator, NULL, &IID_ID3D12GraphicsCommandList, (void **)&s->list), "command list") &&
        vv_d3d_check(ID3D12GraphicsCommandList_Close(s->list), "command list");
}

bool vv_d3d_surface_open(D3d *d, D3dSurface *s, HWND hwnd, unsigned w, unsigned h,
                         bool transparent, VividColor clear) {
    *s = (D3dSurface){.hwnd = hwnd, .width = w ? w : 1, .height = h ? h : 1};
    const D3D12_DESCRIPTOR_HEAP_DESC heap = {.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV,
        .NumDescriptors = D3D_BUFFERS};
    const DXGI_RGBA back = {clear.r, clear.g, clear.b, 1};
    if ((!transparent || FAILED(chain(d, s, true))) && !vv_d3d_check(chain(d, s, false), "swap chain"))
        return false;
    if (!s->layer) IDXGISwapChain3_SetBackgroundColor(s->chain, &back);
    IDXGIFactory4_MakeWindowAssociation(d->factory, hwnd, DXGI_MWA_NO_WINDOW_CHANGES | DXGI_MWA_NO_ALT_ENTER);
    if (!vv_d3d_check(IDXGISwapChain3_SetMaximumFrameLatency(s->chain, 1), "frame latency")) return false;
    s->ready = IDXGISwapChain3_GetFrameLatencyWaitableObject(s->chain);
    return s->ready &&
        vv_d3d_check(ID3D12Device_CreateDescriptorHeap(d->device, &heap, &IID_ID3D12DescriptorHeap,
        (void **)&s->targets), "targets") && buffers(d, s) && commands(d, s);
}

bool vv_d3d_surface_size(D3d *d, D3dSurface *s, unsigned w, unsigned h) {
    if (!w) w = 1;
    if (!h) h = 1;
    if (w == s->width && h == s->height) return true;
    if (!vv_d3d_idle(d)) return false;
    for (unsigned i = 0; i < D3D_BUFFERS; ++i) RELEASE(ID3D12Resource, s->buffers[i]);
    if (!vv_d3d_check(IDXGISwapChain3_ResizeBuffers(s->chain, 0, w, h, DXGI_FORMAT_UNKNOWN,
            DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT), "resize")) return false;
    s->width = w;
    s->height = h;
    return buffers(d, s);
}

bool vv_d3d_surface_shrink(D3d *d, D3dSurface *s) {
    if (!vv_d3d_idle(d) || !vv_d3d_surface_size(d, s, 1, 1)) return false;
    for (unsigned i = 0; i < D3D_FRAMES; ++i) {
        RELEASE(ID3D12Resource, s->frames[i].upload);
        s->frames[i].mapped = NULL;
        s->frames[i].size = 0;
    }
    return true;
}

void vv_d3d_surface_close(D3d *d, D3dSurface *s) {
    if (d->fence) vv_d3d_idle(d);
    RELEASE(ID3D12GraphicsCommandList, s->list);
    for (unsigned i = 0; i < D3D_FRAMES; ++i) {
        RELEASE(ID3D12Resource, s->frames[i].upload);
        RELEASE(ID3D12CommandAllocator, s->frames[i].allocator);
    }
    for (unsigned i = 0; i < D3D_BUFFERS; ++i) RELEASE(ID3D12Resource, s->buffers[i]);
    RELEASE(ID3D12DescriptorHeap, s->targets);
    layer_close(s->layer);
    if (s->ready) CloseHandle(s->ready);
    RELEASE(IDXGISwapChain3, s->chain);
    *s = (D3dSurface){0};
}

bool vv_d3d_surface_ready(D3dSurface *s, unsigned wait) {
    s->idle = s->idle || WaitForSingleObject(s->ready, wait) == WAIT_OBJECT_0;
    return s->idle;
}
#else
typedef int vivid_swap_unused;
#endif
