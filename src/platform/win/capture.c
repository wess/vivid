#if defined(_WIN32)
#include <initguid.h>
#include "film.h"

typedef struct { WCHAR display[CCHDEVICENAME]; HANDLE quit; } Native;

typedef struct {
    VividCapture *capture;
    const WCHAR *display;
    ID3D11Device *device;
    ID3D11DeviceContext *context;
    IDXGIOutputDuplication *copy;
    ID3D11Texture2D *halves, *staging;
    ID3D11ShaderResourceView *view;
    DXGI_OUTDUPL_DESC desc;
    D3D11_TEXTURE2D_DESC surface;
    unsigned level, width, height;
    bool picture;
    WinPointer pointer;
    uint8_t *shape, *out;
    size_t out_bytes;
    unsigned shape_bytes;
} Film;

static void close_film(Film *f) {
    RELEASE(ID3D11ShaderResourceView, f->view);
    RELEASE(ID3D11Texture2D, f->halves);
    RELEASE(ID3D11Texture2D, f->staging);
    RELEASE(IDXGIOutputDuplication, f->copy);
    RELEASE(ID3D11DeviceContext, f->context);
    RELEASE(ID3D11Device, f->device);
    f->picture = false;
}

static IDXGIOutput1 *output(const WCHAR *display, IDXGIAdapter1 **adapter) {
    typedef HRESULT (WINAPI *Create)(REFIID, void **);
    const Create create = WIN_LOAD(Create, L"dxgi.dll", "CreateDXGIFactory1");
    IDXGIFactory1 *factory = NULL;
    IDXGIOutput1 *found = NULL;
    if (!create || FAILED(create(&IID_IDXGIFactory1, (void **)&factory))) return NULL;
    for (UINT a = 0; !found && SUCCEEDED(IDXGIFactory1_EnumAdapters1(factory, a, adapter)); ++a) {
        IDXGIOutput *one = NULL;
        for (UINT o = 0; !found && SUCCEEDED(IDXGIAdapter1_EnumOutputs(*adapter, o, &one)); ++o) {
            DXGI_OUTPUT_DESC desc;
            if (SUCCEEDED(IDXGIOutput_GetDesc(one, &desc)) && desc.AttachedToDesktop &&
                !wcsncmp(desc.DeviceName, display, CCHDEVICENAME))
                IDXGIOutput_QueryInterface(one, &IID_IDXGIOutput1, (void **)&found);
            RELEASE(IDXGIOutput, one);
        }
        if (!found) RELEASE(IDXGIAdapter1, *adapter);
    }
    RELEASE(IDXGIFactory1, factory);
    return found;
}

static HRESULT open_film(Film *f) {
    static const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1,
        D3D_FEATURE_LEVEL_10_0};
    const PFN_D3D11_CREATE_DEVICE create = WIN_LOAD(PFN_D3D11_CREATE_DEVICE,
        L"d3d11.dll", "D3D11CreateDevice");
    IDXGIAdapter1 *adapter = NULL;
    IDXGIOutput1 *from = output(f->display, &adapter);
    HRESULT hr = !from ? DXGI_ERROR_NOT_FOUND : !create ? E_FAIL : create((IDXGIAdapter *)adapter,
        D3D_DRIVER_TYPE_UNKNOWN, NULL, D3D11_CREATE_DEVICE_BGRA_SUPPORT, levels, 3, D3D11_SDK_VERSION,
        &f->device, NULL, &f->context);
    if (SUCCEEDED(hr)) hr = IDXGIOutput1_DuplicateOutput(from, (IUnknown *)f->device, &f->copy);
    if (SUCCEEDED(hr)) IDXGIOutputDuplication_GetDesc(f->copy, &f->desc);
    RELEASE(IDXGIOutput1, from);
    RELEASE(IDXGIAdapter1, adapter);
    if (FAILED(hr)) close_film(f);
    return hr;
}

static bool sideways(const Film *f) {
    return f->desc.Rotation == DXGI_MODE_ROTATION_ROTATE90 ||
        f->desc.Rotation == DXGI_MODE_ROTATION_ROTATE270;
}

static HRESULT prepare(Film *f, const D3D11_TEXTURE2D_DESC *surface) {
    f->surface = *surface;
    f->level = 0;
    f->width = sideways(f) ? surface->Height : surface->Width;
    f->height = sideways(f) ? surface->Width : surface->Height;
    const unsigned whole = f->width, most = f->capture->options.width;
    if (most && most < whole) {
        f->width = most;
        f->height = (unsigned)((uint64_t)f->height * most / whole);
        if (!f->height) f->height = 1;
        while (whole >> (f->level + 1) >= most && surface->Width >> (f->level + 1) &&
                surface->Height >> (f->level + 1))
            f->level++;
    }
    D3D11_TEXTURE2D_DESC d = {.Width = surface->Width, .Height = surface->Height, .MipLevels = f->level + 1,
        .ArraySize = 1, .Format = surface->Format, .SampleDesc.Count = 1, .Usage = D3D11_USAGE_DEFAULT,
        .BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE,
        .MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS};
    HRESULT hr = S_OK;
    if (f->level) hr = ID3D11Device_CreateTexture2D(f->device, &d, NULL, &f->halves);
    if (f->level && SUCCEEDED(hr))
        hr = ID3D11Device_CreateShaderResourceView(f->device, (ID3D11Resource *)f->halves, NULL, &f->view);
    d = (D3D11_TEXTURE2D_DESC){.Width = surface->Width >> f->level, .Height = surface->Height >> f->level,
        .MipLevels = 1, .ArraySize = 1, .Format = surface->Format, .SampleDesc.Count = 1,
        .Usage = D3D11_USAGE_STAGING, .CPUAccessFlags = D3D11_CPU_ACCESS_READ};
    return SUCCEEDED(hr) ? ID3D11Device_CreateTexture2D(f->device, &d, NULL, &f->staging) : hr;
}

static HRESULT keep(Film *f, IDXGIResource *resource) {
    ID3D11Texture2D *screen = NULL;
    HRESULT hr = IDXGIResource_QueryInterface(resource, &IID_ID3D11Texture2D, (void **)&screen);
    if (FAILED(hr)) return hr;
    D3D11_TEXTURE2D_DESC desc;
    ID3D11Texture2D_GetDesc(screen, &desc);
    if (desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM) hr = DXGI_ERROR_UNSUPPORTED;
    else if (!f->staging) hr = prepare(f, &desc);
    if (SUCCEEDED(hr) && f->level) {
        ID3D11DeviceContext_CopySubresourceRegion(f->context, (ID3D11Resource *)f->halves, 0, 0, 0, 0,
            (ID3D11Resource *)screen, 0, NULL);
        ID3D11DeviceContext_GenerateMips(f->context, f->view);
        ID3D11DeviceContext_CopySubresourceRegion(f->context, (ID3D11Resource *)f->staging, 0, 0, 0, 0,
            (ID3D11Resource *)f->halves, f->level, NULL);
    } else if (SUCCEEDED(hr))
        ID3D11DeviceContext_CopyResource(f->context, (ID3D11Resource *)f->staging, (ID3D11Resource *)screen);
    f->picture |= SUCCEEDED(hr);
    RELEASE(ID3D11Texture2D, screen);
    return hr;
}

static HRESULT point(Film *f, const DXGI_OUTDUPL_FRAME_INFO *info) {
    f->pointer.visible = info->PointerPosition.Visible;
    f->pointer.x = info->PointerPosition.Position.x;
    f->pointer.y = info->PointerPosition.Position.y;
    if (!info->PointerShapeBufferSize) return S_OK;
    UINT n = info->PointerShapeBufferSize;
    DXGI_OUTDUPL_POINTER_SHAPE_INFO shape;
    if (!vv_reserve((void **)&f->shape, &f->shape_bytes, n, 1, 16u << 20)) return E_OUTOFMEMORY;
    const HRESULT hr = IDXGIOutputDuplication_GetFramePointerShape(f->copy, n, f->shape, &n, &shape);
    if (SUCCEEDED(hr)) win_pointer_shape(&f->pointer, f->shape, n, &shape);
    return hr;
}

static HRESULT send(Film *f) {
    D3D11_MAPPED_SUBRESOURCE map;
    HRESULT hr = ID3D11DeviceContext_Map(f->context, (ID3D11Resource *)f->staging, 0,
        D3D11_MAP_READ, 0, &map);
    if (FAILED(hr)) return hr;
    const unsigned w = f->surface.Width >> f->level, h = f->surface.Height >> f->level;
    const bool draws = f->pointer.visible && !f->capture->options.hide_cursor;
    VividFrameData data = {.format = VV_PIXELS_BGRA, .width = f->width, .height = f->height, .opaque = true};
    if (draws || f->width != w || f->height != h || f->desc.Rotation > DXGI_MODE_ROTATION_IDENTITY) {
        const size_t need = (size_t)f->width * f->height * 4;
        if (need > f->out_bytes) { free(f->out); f->out = malloc(need); f->out_bytes = f->out ? need : 0; }
        if (f->out) {
            win_resize(map.pData, map.RowPitch, w, h, f->desc.Rotation, f->out, f->width, f->height);
            if (draws)
                win_pointer_draw(&f->pointer, f->out, f->width, f->height,
                    sideways(f) ? f->surface.Height : f->surface.Width,
                    sideways(f) ? f->surface.Width : f->surface.Height);
        }
        data.planes[0] = f->out;
    } else { data.planes[0] = map.pData; data.strides[0] = map.RowPitch; }
    if (data.planes[0]) vv_capture_send(f->capture, &data);
    ID3D11DeviceContext_Unmap(f->context, (ID3D11Resource *)f->staging, 0);
    return data.planes[0] ? S_OK : E_OUTOFMEMORY;
}

static HRESULT step(Film *f) {
    DXGI_OUTDUPL_FRAME_INFO info = {0};
    IDXGIResource *resource = NULL;
    HRESULT hr = IDXGIOutputDuplication_AcquireNextFrame(f->copy, 200, &info, &resource);
    if (hr == DXGI_ERROR_WAIT_TIMEOUT) return S_FALSE;
    if (FAILED(hr)) return hr;
    const bool drawn = info.LastPresentTime.QuadPart != 0, moved = info.LastMouseUpdateTime.QuadPart != 0;
    const bool pointed = f->pointer.visible;
    if (drawn) hr = keep(f, resource);
    if (SUCCEEDED(hr) && moved) hr = point(f, &info);
    RELEASE(IDXGIResource, resource);
    const HRESULT let = IDXGIOutputDuplication_ReleaseFrame(f->copy);
    if (FAILED(hr) || FAILED(let)) return FAILED(hr) ? hr : let;
    const bool pointer = moved && (pointed || f->pointer.visible) && !f->capture->options.hide_cursor;
    return f->picture && (drawn || pointer) ? send(f) : S_FALSE;
}

/* The lock screen, a dialog for more rights and a new screen mode take the picture away. */
static bool passing(HRESULT hr) {
    return hr == DXGI_ERROR_ACCESS_LOST || hr == E_ACCESSDENIED || hr == DXGI_ERROR_SESSION_DISCONNECTED;
}

static const char *reason(HRESULT hr) {
    return hr == DXGI_ERROR_NOT_FOUND ? "The display is gone" : hr == DXGI_ERROR_NOT_CURRENTLY_AVAILABLE ?
        "Too many programs film the screen" :
        hr == DXGI_ERROR_UNSUPPORTED ? "The graphics driver can't film this display" :
        "The screen can't be filmed";
}

static DWORD WINAPI film(void *data) {
    enum { HIGH_RESOLUTION = 2, PATIENCE = 5 };
    VividCapture *c = data;
    Native *n = c->native;
    const HANDLE quit = n->quit;
    HANDLE timer = CreateWaitableTimerExW(NULL, NULL, HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!timer) timer = CreateWaitableTimerExW(NULL, NULL, 0, TIMER_ALL_ACCESS);
    Film f = {.capture = c, .display = n->display};
    const double every = 1.0 / c->options.rate;
    double due = 0, well = 0;
    double rest = 0, retry = 0.1;
    for (;;) {
        const LARGE_INTEGER until = {.QuadPart = -(LONGLONG)(rest * 1e7)};
        const HANDLE handles[] = {quit, timer};
        const bool timed = rest > 0 && timer && SetWaitableTimer(timer, &until, 0, NULL, NULL, FALSE);
        if (WaitForMultipleObjects(timed ? 2 : 1, handles, FALSE,
                timed ? INFINITE : (DWORD)ceil(rest * 1000)) == WAIT_OBJECT_0) break;
        const bool opened = f.copy != NULL;
        const HRESULT hr = opened ? step(&f) : open_film(&f);
        const double now = vv_now();
        if (SUCCEEDED(hr)) {
            vv_capture_stage(c, VV_CAPTURE_RUNNING, NULL);
            well = now;
            if (opened && hr == S_OK) { due = (now - due > every ? now : due) + every; retry = 0.1; }
            rest = !opened ? 0 : hr == S_OK ? fmax(due - now, 0) : 0.004;
            continue;
        }
        close_film(&f);
        if (!passing(hr) && now - well > PATIENCE) {
            vv_capture_stage(c, well > 0 ? VV_CAPTURE_STOPPED : VV_CAPTURE_FAILED, reason(hr));
            break;
        }
        rest = retry;
        retry = fmin(retry * 2, 1);
    }
    close_film(&f);
    free(f.pointer.dots);
    free(f.shape);
    free(f.out);
    if (timer) CloseHandle(timer);
    vv_lock(&c->lock);
    n->quit = NULL;
    vv_unlock(&c->lock);
    CloseHandle(quit);
    vv_capture_drop(c);
    return 0;
}

static bool start(void *host, VividCapture *c) {
    (void)host;
    Native *n = calloc(1, sizeof(*n));
    if (!n) return false;
    c->native = n;
    n->quit = win_display_name(c->options.display, n->display) ? CreateEventW(NULL, TRUE, FALSE, NULL) : NULL;
    if (!n->quit) return false;
    const HANDLE thread = CreateThread(NULL, 0, film, vv_capture_keep(c), 0, NULL);
    if (thread) { CloseHandle(thread); return true; }
    CloseHandle(n->quit);
    vv_capture_drop(c);
    return false;
}

static void stop(VividCapture *c) {
    const Native *n = c->native;
    vv_lock(&c->lock);
    if (n->quit) SetEvent(n->quit);
    vv_unlock(&c->lock);
}

const VvCaptureHost win_capture = {.start = start, .stop = stop};
#else
typedef int vivid_capture_win_unused;
#endif
