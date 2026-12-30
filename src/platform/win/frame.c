#if defined(_WIN32)
#include "host.h"

#include <shellapi.h>
#include <windowsx.h>

DWORD win_style(const VividApp *a) {
    const bool popup = a->kind == VV_WINDOW_POPUP;
    DWORD style = WS_CLIPCHILDREN | (popup || a->frame == VV_FRAME_NONE ? WS_POPUP : WS_OVERLAPPED |
        WS_CAPTION);
    if (!popup)
        style |= WS_SYSMENU | (a->no_minimize ? 0u : WS_MINIMIZEBOX) |
            (a->fixed_size ? 0u : WS_THICKFRAME | WS_MAXIMIZEBOX);
    return style;
}

DWORD win_extended(const VividApp *a) {
    return a->kind == VV_WINDOW_POPUP ? WS_EX_TOOLWINDOW | WS_EX_TOPMOST :
           a->kind == VV_WINDOW_FLOATING ? WS_EX_TOPMOST | WS_EX_APPWINDOW : WS_EX_APPWINDOW;
}

static bool bare(const WinWindow *w) {
    return w->fullscreen || w->ui->app.frame == VV_FRAME_NONE || w->ui->app.kind == VV_WINDOW_POPUP;
}

RECT win_margins(const WinWindow *w, unsigned dpi) {
    RECT r = {0};
    if (bare(w)) return r;
    AdjustWindowRectExForDpi(&r, w->style, FALSE, w->extended, dpi);
    return (RECT){-r.left, w->ui->app.frame == VV_FRAME_HIDDEN ? 0 : -r.top, r.right, r.bottom};
}

static int thickness(const WinWindow *w) {
    return GetSystemMetricsForDpi(SM_CXPADDEDBORDER, w->dpi) + GetSystemMetricsForDpi(SM_CYSIZEFRAME, w->dpi);
}

/* A taskbar that hides itself needs one free pixel to come back. */
static void leave_taskbar(RECT *r, const MONITORINFO *info) {
    LONG *const sides[] = {[ABE_LEFT] = &r->left, [ABE_TOP] = &r->top, [ABE_RIGHT] = &r->right,
        [ABE_BOTTOM] = &r->bottom};
    for (UINT edge = ABE_LEFT; edge <= ABE_BOTTOM; ++edge) {
        APPBARDATA bar = {.cbSize = sizeof(bar), .uEdge = edge, .rc = info->rcMonitor};
        if (SHAppBarMessage(ABM_GETAUTOHIDEBAREX, &bar))
            *sides[edge] += edge == ABE_LEFT || edge == ABE_TOP ? 1 : -1;
    }
}

static void measure(const WinWindow *w, WPARAM wp, LPARAM lp) {
    RECT *r = (RECT *)lp;
    const RECT whole = *r;
    MONITORINFO info = {.cbSize = sizeof(info)};
    const bool zoomed = !w->fullscreen && IsZoomed(w->hwnd) &&
                        GetMonitorInfoW(MonitorFromRect(&whole, MONITOR_DEFAULTTONEAREST), &info);
    if (!bare(w)) {
        DefWindowProcW(w->hwnd, WM_NCCALCSIZE, wp, lp);
        r->top = whole.top;
    }
    if (!zoomed) return;
    const RECT hung = *r;
    IntersectRect(r, &hung, &info.rcWork);
    leave_taskbar(r, &info);
}

static void limits(const WinWindow *w, MINMAXINFO *to) {
    const VividApp *a = &w->ui->app;
    const RECT edge = win_margins(w, w->dpi);
    const int across = edge.left + edge.right, down = edge.top + edge.bottom, dpi = (int)w->dpi;
    if (a->fixed_size) return;
    const int narrow = a->kind ? 1 : a->width && a->width < 480 ? (int)a->width : 480;
    const int low = a->kind ? 1 : a->height && a->height < 360 ? (int)a->height : 360;
    to->ptMinTrackSize.x = MulDiv(a->min_width ? (int)a->min_width : narrow, dpi, 96) + across;
    to->ptMinTrackSize.y = MulDiv(a->min_height ? (int)a->min_height : low, dpi, 96) + down;
    if (a->max_width) to->ptMaxTrackSize.x = MulDiv((int)a->max_width, dpi, 96) + across;
    if (a->max_height) to->ptMaxTrackSize.y = MulDiv((int)a->max_height, dpi, 96) + down;
}

VividArea win_area(const WinWindow *w, POINT screen) {
    RECT r;
    if (w->closed || !ScreenToClient(w->hwnd, &screen) ||
            !GetClientRect(w->hwnd, &r) || !PtInRect(&r, screen)) return VV_AREA_NONE;
    const float scale = (float)w->dpi / USER_DEFAULT_SCREEN_DPI;
    return vv_area(w->ui, (float)screen.x / scale, (float)screen.y / scale);
}

static LRESULT edge_at(const WinWindow *w, POINT at) {
    static const LRESULT hits[3][3] = {{HTTOPLEFT, HTTOP, HTTOPRIGHT}, {HTLEFT, HTCLIENT, HTRIGHT},
        {HTBOTTOMLEFT, HTBOTTOM, HTBOTTOMRIGHT}};
    RECT r;
    if (w->ui->app.fixed_size || w->fullscreen || w->ui->app.kind == VV_WINDOW_POPUP || IsZoomed(w->hwnd) ||
        !GetWindowRect(w->hwnd, &r)) return HTCLIENT;
    const bool none = w->ui->app.frame == VV_FRAME_NONE;
    const int size = none ? MulDiv(5, (int)w->dpi, 96) : thickness(w), corner = size * 2;
    if (!none)
        return at.y < r.top + size ? hits[0][at.x < r.left + corner ? 0 : at.x >= r.right - corner ? 2 : 1] :
            HTCLIENT;
    const bool top = at.y < r.top + size, bottom = at.y >= r.bottom - size, left = at.x < r.left + size,
        right = at.x >= r.right - size;
    if (!top && !bottom && !left && !right) return HTCLIENT;
    const int row = at.y < r.top + corner ? 0 : at.y >= r.bottom - corner ? 2 : 1;
    const int column = at.x < r.left + corner ? 0 : at.x >= r.right - corner ? 2 : 1;
    return hits[row][column];
}

static LRESULT hit(const WinWindow *w, WPARAM wp, LPARAM lp) {
    static const LRESULT parts[] = {HTCLIENT, HTCAPTION, HTCLOSE, HTMINBUTTON, HTMAXBUTTON};
    const POINT at = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    const LRESULT found = DefWindowProcW(w->hwnd, WM_NCHITTEST, wp, lp);
    if (found != HTCLIENT && !bare(w)) return found;
    const LRESULT edge = w->ui->app.frame == VV_FRAME_SYSTEM ? HTCLIENT : edge_at(w, at);
    const VividArea area = win_area(w, at);
    return edge != HTCLIENT ? edge : area == VV_AREA_DRAG && w->ui->app.no_move ? HTCLIENT : parts[area];
}

/* Returning true for the zoom button is what makes Windows 11 offer its layouts. */
static bool part(WinWindow *w, UINT message, LPARAM lp) {
    POINT at = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    const VividArea area = win_area(w, at);
    if (!area) {
        if (message == WM_NCMOUSEMOVE && !w->ui->primary_down) vivid_leave(w->ui);
        return false;
    }
    ScreenToClient(w->hwnd, &at);
    if (message == WM_NCMOUSEMOVE) win_move(w, at, true);
    if (area == VV_AREA_DRAG) return false;
    if (message == WM_NCLBUTTONDOWN || message == WM_NCLBUTTONDBLCLK) {
        w->area = area;
        win_press(w, VV_PRIMARY, at);
    }
    return true;
}

bool win_frame(WinWindow *w, UINT message, WPARAM wp, LPARAM lp, LRESULT *out) {
    const bool custom = w->ui->app.frame != VV_FRAME_SYSTEM || bare(w);
    switch (message) {
        case WM_NCCALCSIZE:
            if (!custom || !wp) return false;
            measure(w, wp, lp);
            return true;
        case WM_NCACTIVATE: /* Without a region, the system does not draw its classic title bar. */
            if (custom) *out = DefWindowProcW(w->hwnd, message, wp, -1);
            return custom;
        case WM_GETMINMAXINFO: limits(w, (MINMAXINFO *)lp); return true;
        case WM_NCHITTEST: *out = hit(w, wp, lp); return true;
        case WM_NCMOUSELEAVE:
            w->inside = false;
            if (!w->closed && !w->ui->primary_down) vivid_leave(w->ui);
            return false;
        case WM_NCMOUSEMOVE: case WM_NCLBUTTONDOWN: case WM_NCLBUTTONDBLCLK: case WM_NCLBUTTONUP:
        case WM_NCRBUTTONDOWN: case WM_NCRBUTTONUP: return !w->closed && part(w, message, lp);
        default: return false;
    }
}
#else
typedef int vivid_frame_win_unused;
#endif
