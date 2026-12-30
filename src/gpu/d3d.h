#ifndef VIVID_D3D_H
#define VIVID_D3D_H
#include "../platform/win/base.h"

#define WIDL_C_INLINE_WRAPPERS
#include <initguid.h>
#include <d3d12.h>
#include <dxgi1_4.h>

enum { D3D_FRAMES = 2, D3D_BUFFERS = 2 };

typedef struct {
    ID3D12Resource *texture;
    uint64_t version, revision;
    bool shown;
} D3dTexture;

typedef struct {
    IDXGIFactory4 *factory;
    ID3D12Device *device;
    ID3D12CommandQueue *queue;
    ID3D12RootSignature *signature;
    ID3D12PipelineState *pipeline;
    ID3D12DescriptorHeap *views;
    ID3D12Fence *fence;
    HANDLE event;
    uint64_t submitted;
    unsigned view_step, target_step;
    D3dTexture *textures;
    unsigned count, capacity, view_count;
    bool software;
} D3d;

typedef struct {
    ID3D12CommandAllocator *allocator;
    ID3D12Resource *upload;
    size_t size;
    uint8_t *mapped;
    uint64_t fence;
} D3dFrame;

typedef struct D3dLayer D3dLayer;

typedef struct {
    HWND hwnd;
    IDXGISwapChain3 *chain;
    HANDLE ready;
    D3dLayer *layer;
    ID3D12DescriptorHeap *targets;
    ID3D12Resource *buffers[D3D_BUFFERS];
    ID3D12GraphicsCommandList *list;
    D3dFrame frames[D3D_FRAMES];
    unsigned width, height, index;
    bool idle, occluded;
} D3dSurface;

bool vv_d3d_open(D3d *d);
void vv_d3d_close(D3d *d);
bool vv_d3d_check(HRESULT hr, const char *what);
bool vv_d3d_idle(D3d *d);
/* One when a frame was submitted, zero when the window can't show one, below zero on failure. */
int vv_d3d_draw(D3d *d, D3dSurface *s, VvHub *hub, const Vivid *ui, unsigned w, unsigned h);

bool vv_d3d_pipeline(D3d *d);

D3D12_RESOURCE_BARRIER vv_d3d_barrier(ID3D12Resource *r, D3D12_RESOURCE_STATES from,
                                      D3D12_RESOURCE_STATES to);
bool vv_d3d_buffer(D3d *d, D3dFrame *f, size_t bytes);
bool vv_d3d_prepare(D3d *d, const VvHub *hub, size_t *bytes);
void vv_d3d_upload(D3d *d, VvHub *hub, D3dFrame *f, size_t at, ID3D12GraphicsCommandList *list);

bool vv_d3d_surface_open(D3d *d, D3dSurface *s, HWND hwnd, unsigned w, unsigned h,
                         bool transparent, VividColor clear);
bool vv_d3d_surface_size(D3d *d, D3dSurface *s, unsigned w, unsigned h);
bool vv_d3d_surface_shrink(D3d *d, D3dSurface *s);
void vv_d3d_surface_close(D3d *d, D3dSurface *s);
bool vv_d3d_surface_ready(D3dSurface *s, unsigned wait);
#endif
