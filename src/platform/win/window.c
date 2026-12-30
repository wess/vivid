#if defined(_WIN32)
#include "host.h"

bool win_window_ask(WinWindow *w) {
    if (w->closed) return true;
    if (!vv_close_window(w->ui) || w->closed) return w->closed;
    if (w->ui->app.stay_open) {
        ShowWindow(w->hwnd, SW_HIDE);
        win_window_state(w);
        return false;
    }
    return w->closed = true;
}

void win_window_state(WinWindow *w) {
    RECT r;
    if (w->closed || !GetWindowRect(w->hwnd, &r)) return;
    VividWindowState *s = &w->ui->shown;
    s->hidden = !IsWindowVisible(w->hwnd);
    s->minimized = IsIconic(w->hwnd) != 0;
    s->fullscreen = w->fullscreen;
    s->maximized = !w->fullscreen && IsZoomed(w->hwnd);
    if (s->minimized) return; /* The system parks it off the screen. */
    s->frame = win_points(&r);
    if (w->restore && w->ready && !s->fullscreen && !s->maximized) *w->restore = s->frame;
}

bool win_window_visible(const WinWindow *w) {
    DWORD cloaked = 0;
    if (w->closed || !IsWindowVisible(w->hwnd) || IsIconic(w->hwnd)) return false;
    DwmGetWindowAttribute(w->hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
    return !cloaked;
}

void win_window_render(WinWindow *w) {
    RECT r;
    if (w->closed || !GetClientRect(w->hwnd, &r)) return;
    if (w->drawing || vv_busy(w->ui)) { w->ui->dirty = true; return; }
    const float scale = (float)w->dpi / USER_DEFAULT_SCREEN_DPI;
    const float width = (float)r.right / scale, height = (float)r.bottom / scale;
    if (width < 1 || height < 1) return;
    WinApp *app = w->app;
    w->drawing = true;
    w->shrunk = false;
    int drew = -1;
    if (vivid_frame(w->ui, width, height, scale, vv_now())) {
        drew = vv_d3d_draw(&app->gpu, &w->surface, app->hub, w->ui, (unsigned)r.right, (unsigned)r.bottom);
        if (drew < 0 && win_recover(app)) drew = 0;
    }
    w->drawing = false;
    w->hold = 0;
    if (drew < 0) { app->result = 1; app->stopped = true; return; }
    if (!drew) {
        w->ui->dirty = true;
        w->hold = w->surface.occluded ? vv_now() + 1 : 0;
        return;
    }
    app->frames++;
    if (!w->drawn++) vv_ready(w->ui);
}

void win_window_shrink(WinWindow *w) {
    /* A window on another desktop keeps its picture, because the system can show it at any moment. */
    if (w->shrunk || w->closed || w->drawing || !w->drawn || (IsWindowVisible(w->hwnd) && !IsIconic(w->hwnd)))
        return;
    w->shrunk = true;
    w->ui->dirty = true;
    if (!vv_d3d_surface_shrink(&w->app->gpu, &w->surface) && !win_recover(w->app)) {
        w->app->result = 1;
        w->app->stopped = true;
    }
}

static bool on_screen(const RECT *r) {
    MONITORINFO info = {.cbSize = sizeof(info)};
    RECT seen;
    const HMONITOR monitor = MonitorFromRect(r, MONITOR_DEFAULTTONULL);
    return monitor && GetMonitorInfoW(monitor, &info) && IntersectRect(&seen, r, &info.rcWork) &&
           seen.right - seen.left > 80 && seen.bottom - seen.top > 40;
}

static RECT start(const WinWindow *w, const WinWindow *parent) {
    const VividApp *a = &w->ui->app;
    unsigned dpi;
    if (a->restore && a->restore->w >= 1 && a->restore->h >= 1 && a->restore->w < 32768 &&
            a->restore->h < 32768) {
        const RECT saved = win_pixels(*a->restore, &dpi);
        if (on_screen(&saved)) return saved;
    }
    POINT pointer = {0, 0};
    RECT from = {0};
    MONITORINFO info = {.cbSize = sizeof(info)};
    GetCursorPos(&pointer);
    if (parent) GetWindowRect(parent->hwnd, &from);
    const HMONITOR chosen = win_display_find(a->display);
    const HMONITOR monitor = chosen ? chosen : parent ? MonitorFromRect(&from, MONITOR_DEFAULTTONEAREST) :
                             MonitorFromPoint(pointer, MONITOR_DEFAULTTOPRIMARY);
    GetMonitorInfoW(monitor, &info);
    dpi = win_dpi(monitor);
    const RECT frame = win_margins(w, dpi), work = info.rcWork;
    LONG width = MulDiv(a->width ? (int)a->width : 1024, (int)dpi, 96) + frame.left + frame.right;
    LONG height = MulDiv(a->height ? (int)a->height : 720, (int)dpi, 96) + frame.top + frame.bottom;
    if (!a->fixed_size && width > work.right - work.left) width = work.right - work.left;
    if (!a->fixed_size && height > work.bottom - work.top) height = work.bottom - work.top;
    LONG x = work.left + (work.right - work.left - width) / 2,
        y = work.top + (work.bottom - work.top - height) / 2;
    if (parent && !chosen) {
        x = from.left + MulDiv(28, (int)dpi, 96);
        y = from.top + MulDiv(28, (int)dpi, 96);
    }
    if (y < work.top) y = work.top;
    return (RECT){x, y, x + width, y + height};
}

static void show(WinWindow *w) {
    const VividApp *a = &w->ui->app;
    const bool quiet = a->unfocused || a->kind == VV_WINDOW_POPUP;
    w->opening = true;
    /* The first frame is ready before the window shows, so it never flashes. */
    if (vv_d3d_surface_ready(&w->surface, 100)) win_window_render(w);
    if (!w->app->stopped) {
        ShowWindow(w->hwnd, a->maximized ? SW_SHOWMAXIMIZED : quiet ? SW_SHOWNOACTIVATE : SW_SHOWNORMAL);
        if (a->fullscreen) win_fullscreen(w, true);
        if (!quiet) SetForegroundWindow(w->hwnd);
        w->hold = 0;
    }
    w->opening = false;
}

WinWindow *win_window_open(WinApp *app, Vivid *ui, WinWindow *parent) {
    const VividApp *a = &ui->app;
    WinWindow *w = calloc(1, sizeof(*w));
    if (!w || !vv_reserve((void **)&app->windows, &app->capacity, (size_t)app->count + 1,
            sizeof(*app->windows), 256)) {
        free(w);
        return NULL;
    }
    w->app = app;
    w->ui = ui;
    w->restore = a->restore;
    w->style = win_style(a);
    w->extended = win_extended(a);
    if (a->backdrop == VV_BACKDROP_TRANSPARENT || (a->backdrop == VV_BACKDROP_BLURRED && win_blurs()))
        w->extended |= WS_EX_NOREDIRECTIONBITMAP;
    WCHAR *title = win_wide(a->title ? a->title : "Vivid");
    const RECT at = start(w, parent);
    const HWND owner = parent && a->kind == VV_WINDOW_POPUP ? parent->hwnd : NULL;
    CreateWindowExW(w->extended, win_class, title ? title : L"", w->style, at.left, at.top,
        at.right - at.left, at.bottom - at.top, owner, NULL, GetModuleHandleW(NULL), w);
    free(title);
    if (!w->hwnd || !win_surface(w)) {
        vv_d3d_surface_close(&app->gpu, &w->surface);
        if (w->hwnd) { SetWindowLongPtrW(w->hwnd, GWLP_USERDATA, 0); DestroyWindow(w->hwnd); }
        free(w);
        return NULL;
    }
    ui->window = w;
    app->windows[app->count++] = w;
    win_theme_apply(w);
    /* A custom frame only takes effect when the system measures the window again. */
    SetWindowPos(w->hwnd, NULL, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
        SWP_NOACTIVATE | SWP_FRAMECHANGED);
    if (app->ole) w->drop = win_drop_open(w);
    win_caret(app, ui, false, (VividRect){0});
    w->ready = true;
    if (!a->hidden) show(w);
    win_window_state(w);
    return w;
}

void win_window_close(WinWindow *w) {
    WinApp *app = w->app;
    vv_webs_close(w->ui);
    const HWND hwnd = w->hwnd;
    win_asks_cancel(app, w->ui);
    win_drop_close(w->drop, hwnd);
    vv_d3d_surface_close(&app->gpu, &w->surface);
    if (hwnd) {
        for (unsigned i = 0; i < app->count; ++i)
            if (app->windows[i]->hwnd && GetWindow(app->windows[i]->hwnd, GW_OWNER) == hwnd)
                SetWindowLongPtrW(app->windows[i]->hwnd, GWLP_HWNDPARENT, 0);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        DestroyWindow(hwnd);
    }
    w->ui->window = NULL;
    free(w);
}
#else
typedef int vivid_window_win_unused;
#endif
