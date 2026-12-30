#if defined(_WIN32)
#include "host.h"

bool win_surface(WinWindow *w) {
    RECT r;
    const bool clear = (w->extended & WS_EX_NOREDIRECTIONBITMAP) != 0;
    return GetClientRect(w->hwnd, &r) && vv_d3d_surface_open(&w->app->gpu, &w->surface, w->hwnd,
        (unsigned)r.right, (unsigned)r.bottom, clear, w->ui->app.clear);
}

/* A driver update or a crash takes the device away with everything on it. */
bool win_recover(WinApp *app) {
    const double now = vv_now();
    app->losses = now - app->lost > 30 ? 1 : app->losses + 1;
    app->lost = now;
    for (unsigned i = 0; i < app->count; ++i) vv_d3d_surface_close(&app->gpu, &app->windows[i]->surface);
    vv_d3d_close(&app->gpu);
    if (app->losses > 3) return false;
    bool ok = vv_d3d_open(&app->gpu);
    for (unsigned i = 0; ok && i < app->count; ++i) {
        WinWindow *w = app->windows[i];
        if (w->hwnd) ok = win_surface(w);
    }
    if (!ok) return false;
    vv_images_lost(app->hub);
    vv_dirty_all(app->hub);
    return true;
}
#else
typedef int vivid_device_unused;
#endif
