#if defined(_WIN32)
#include "host.h"

#include <shellscalingapi.h>

typedef struct { HMONITOR handle; MONITORINFOEXW info; float scale, x, y; } Display;
typedef struct { Display items[64]; unsigned count; } Displays;

unsigned win_dpi(HMONITOR monitor) {
    UINT x = 0, y = 0;
    return monitor && SUCCEEDED(GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &x, &y)) &&
        x ? x : USER_DEFAULT_SCREEN_DPI;
}

static BOOL CALLBACK add(HMONITOR monitor, HDC context, RECT *r, LPARAM out) {
    Displays *all = (Displays *)out;
    (void)context; (void)r;
    if (all->count == sizeof(all->items) / sizeof(*all->items)) return FALSE;
    Display *d = &all->items[all->count];
    *d = (Display){.handle = monitor, .scale = (float)win_dpi(monitor) / USER_DEFAULT_SCREEN_DPI};
    d->info.cbSize = sizeof(d->info);
    all->count += GetMonitorInfoW(monitor, (MONITORINFO *)&d->info) != 0;
    return TRUE;
}

static float origin(LONG low, LONG high, float scale, float primary) {
    return high <= 0 && low < 0 ? (float)high / primary - (float)(high - low) / scale : (float)low / primary;
}

static void list(Displays *all) {
    float primary = 1;
    all->count = 0;
    EnumDisplayMonitors(NULL, NULL, add, (LPARAM)all);
    for (unsigned i = 0; i < all->count; ++i)
        if (all->items[i].info.dwFlags & MONITORINFOF_PRIMARY) primary = all->items[i].scale;
    for (unsigned i = 0; i < all->count; ++i) {
        Display *d = &all->items[i];
        const RECT r = d->info.rcMonitor;
        d->x = origin(r.left, r.right, d->scale, primary);
        d->y = origin(r.top, r.bottom, d->scale, primary);
    }
}

static VividRect convert(const Display *d, RECT r) {
    const RECT at = d->info.rcMonitor;
    return (VividRect){d->x + (float)(r.left - at.left) / d->scale, d->y + (float)(r.top - at.top) / d->scale,
                       (float)(r.right - r.left) / d->scale, (float)(r.bottom - r.top) / d->scale};
}

VividRect win_points(const RECT *pixels) {
    Displays all;
    list(&all);
    const HMONITOR monitor = MonitorFromRect(pixels, MONITOR_DEFAULTTONEAREST);
    const Display *d = NULL;
    for (unsigned i = 0; i < all.count; ++i) if (!d || all.items[i].handle == monitor) d = &all.items[i];
    return d ? convert(d, *pixels) : (VividRect){(float)pixels->left, (float)pixels->top,
        (float)(pixels->right - pixels->left), (float)(pixels->bottom - pixels->top)};
}

static float outside(float at, float low, float size) { return vv_max(vv_max(low - at, at - low - size), 0); }

RECT win_pixels(VividRect r, unsigned *dpi) {
    Displays all;
    list(&all);
    const Display *best = NULL;
    float least = INFINITY;
    const float x = r.x + r.w / 2, y = r.y + r.h / 2;
    for (unsigned i = 0; i < all.count; ++i) {
        const VividRect at = convert(&all.items[i], all.items[i].info.rcMonitor);
        const float distance = outside(x, at.x, at.w) + outside(y, at.y, at.h);
        if (distance < least) { least = distance; best = &all.items[i]; }
    }
    const float scale = best ? best->scale : 1;
    const LONG left = (best ? best->info.rcMonitor.left : 0) +
        lroundf(vv_clamp((r.x - (best ? best->x : 0)) * scale, -1e6f, 1e6f));
    const LONG top = (best ? best->info.rcMonitor.top : 0) +
        lroundf(vv_clamp((r.y - (best ? best->y : 0)) * scale, -1e6f, 1e6f));
    *dpi = (unsigned)lroundf(scale * USER_DEFAULT_SCREEN_DPI);
    return (RECT){left, top, left + lroundf(vv_clamp(r.w, 0, 65536) * scale),
        top + lroundf(vv_clamp(r.h, 0, 65536) * scale)};
}

/* The monitor's device path survives a restart, unlike the adapter's name. */
static void identify(const Display *d, char out[40]) {
    DISPLAY_DEVICEW device = {.cb = sizeof(device)};
    char *path = win_utf8(EnumDisplayDevicesW(d->info.szDevice, 0, &device, EDD_GET_DEVICE_INTERFACE_NAME) &&
        device.DeviceID[0] ? device.DeviceID : d->info.szDevice, -1);
    vv_display_id(out, path ? path : "");
    free(path);
}

static VividDisplay describe(const Display *d) {
    DISPLAY_DEVICEW device = {.cb = sizeof(device)};
    VividDisplay out = {.bounds = convert(d, d->info.rcMonitor), .work = convert(d, d->info.rcWork),
        .scale = d->scale, .primary = (d->info.dwFlags & MONITORINFOF_PRIMARY) != 0};
    char *name = win_utf8(EnumDisplayDevicesW(d->info.szDevice, 0, &device, 0) &&
        device.DeviceString[0] ? device.DeviceString : d->info.szDevice, -1);
    snprintf(out.name, sizeof(out.name), "%s", name ? name : "");
    free(name);
    identify(d, out.id);
    return out;
}

size_t win_displays(void *data, VividDisplay *out, size_t capacity) {
    Displays all;
    (void)data;
    list(&all);
    for (unsigned i = 0; out && i < all.count && i < capacity; ++i) out[i] = describe(&all.items[i]);
    return all.count;
}

bool win_window_display(void *data, const Vivid *ui, VividDisplay *out) {
    Displays all;
    const WinWindow *w = win_find(data, ui);
    if (!w) return false;
    list(&all);
    const HMONITOR monitor = MonitorFromWindow(w->hwnd, MONITOR_DEFAULTTONEAREST);
    for (unsigned i = 0; i < all.count; ++i)
        if (all.items[i].handle == monitor) { *out = describe(&all.items[i]); return true; }
    return false;
}

HMONITOR win_display_find(const char *id) {
    Displays all;
    list(&all);
    for (unsigned i = 0; id && *id && i < all.count; ++i) {
        char own[40];
        identify(&all.items[i], own);
        if (!strcmp(own, id)) return all.items[i].handle;
    }
    return NULL;
}

bool win_display_name(unsigned index, WCHAR name[CCHDEVICENAME]) {
    Displays all;
    list(&all);
    if (index >= all.count) return false;
    memcpy(name, all.items[index].info.szDevice, CCHDEVICENAME * sizeof(*name));
    return true;
}
#else
typedef int vivid_display_win_unused;
#endif
