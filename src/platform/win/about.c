#if defined(_WIN32)
#include "host.h"

typedef struct { const WinApp *app; Vivid **out; size_t capacity, count; bool visible; } Order;

static BOOL CALLBACK next(HWND hwnd, LPARAM data) {
    Order *o = (Order *)data;
    for (unsigned i = 0; i < o->app->count; ++i) {
        const WinWindow *w = o->app->windows[i];
        if (w->hwnd != hwnd || w->closed || !IsWindowVisible(hwnd) == o->visible) continue;
        if (o->count < o->capacity) o->out[o->count] = w->ui;
        o->count++;
    }
    return TRUE;
}

size_t win_windows(void *data, Vivid **out, size_t capacity) {
    Order order = {.app = data, .out = out, .capacity = capacity, .visible = true};
    EnumWindows(next, (LPARAM)&order);
    order.visible = false;
    EnumWindows(next, (LPARAM)&order);
    return order.count;
}

bool win_window_native(void *data, const Vivid *ui, VividNative *out) {
    const WinWindow *w = win_find(data, ui);
    if (!w) return false;
    *out = (VividNative){.kind = VV_NATIVE_WINDOWS, .window = w->hwnd, .display = GetModuleHandleW(NULL)};
    return true;
}

static const char *maker(UINT vendor) {
    switch (vendor) {
        case 0x1002: return "AMD";
        case 0x10de: return "NVIDIA";
        case 0x1414: return "Microsoft";
        case 0x5143: return "Qualcomm";
        case 0x8086: return "Intel";
        default: return "";
    }
}

bool win_gpu(void *data, VividGpu *out) {
    const WinApp *app = data;
    IDXGIAdapter1 *adapter = NULL;
    DXGI_ADAPTER_DESC1 about;
    LARGE_INTEGER version;
    if (!app->gpu.device) return false;
    const LUID id = ID3D12Device_GetAdapterLuid(app->gpu.device);
    if (FAILED(IDXGIFactory4_EnumAdapterByLuid(app->gpu.factory, id, &IID_IDXGIAdapter1, (void **)&adapter)))
        return false;
    const bool ok = SUCCEEDED(IDXGIAdapter1_GetDesc1(adapter, &about));
    if (ok) {
        about.Description[sizeof(about.Description) / sizeof(*about.Description) - 1] = 0;
        char *name = win_utf8(about.Description, -1);
        snprintf(out->name, sizeof(out->name), "%s", name ? name : "");
        free(name);
        snprintf(out->driver, sizeof(out->driver), "%s", maker(about.VendorId));
        out->software = app->gpu.software || about.Flags & DXGI_ADAPTER_FLAG_SOFTWARE;
        if (SUCCEEDED(IDXGIAdapter1_CheckInterfaceSupport(adapter, &IID_IDXGIDevice, &version)))
            snprintf(out->version, sizeof(out->version), "%u.%u.%u.%u", HIWORD(version.HighPart),
                LOWORD(version.HighPart), HIWORD(version.LowPart), LOWORD(version.LowPart));
    }
    RELEASE(IDXGIAdapter1, adapter);
    return ok;
}
#else
typedef int vivid_about_win_unused;
#endif
