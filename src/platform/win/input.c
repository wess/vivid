#if defined(_WIN32)
#include "host.h"

#include <windowsx.h>

static VividPointer pointer(const WinWindow *w, VividEventKind kind, POINT at) {
    const float scale = (float)w->dpi / USER_DEFAULT_SCREEN_DPI;
    return (VividPointer){.kind = kind, .x = (float)at.x / scale, .y = (float)at.y / scale,
        .modifiers = win_modifiers()};
}

void win_move(WinWindow *w, POINT at, bool frame) {
    if (!w->inside) {
        TRACKMOUSEEVENT track = {.cbSize = sizeof(track), .dwFlags = TME_LEAVE | (frame ? TME_NONCLIENT : 0u),
            .hwndTrack = w->hwnd};
        w->inside = TrackMouseEvent(&track) != 0;
    } else if (at.x == w->at.x && at.y == w->at.y) {
        return; /* The system repeats moves when windows change. */
    }
    w->at = at;
    vivid_mouse(w->ui, pointer(w, VV_POINTER_MOVE, at));
}

static int count(WinWindow *w, int button, POINT at) {
    const LONG now = GetMessageTime();
    const int x = GetSystemMetricsForDpi(SM_CXDOUBLECLK, w->dpi) / 2,
        y = GetSystemMetricsForDpi(SM_CYDOUBLECLK, w->dpi) / 2;
    const bool again = w->clicks && button == w->click_button &&
        (DWORD)now - (DWORD)w->click_time <= GetDoubleClickTime() && abs((int)(at.x - w->click.x)) <= x &&
        abs((int)(at.y - w->click.y)) <= y;
    w->clicks = again ? w->clicks + 1 : 1;
    w->click_button = button;
    w->click_time = now;
    w->click = at;
    return w->clicks;
}

void win_press(WinWindow *w, VividButton button, POINT at) {
    VividPointer p = pointer(w, VV_POINTER_DOWN, at);
    p.button = button;
    p.clicks = count(w, button, at);
    p.first = w->waking;
    w->waking = false;
    if (GetFocus() != w->hwnd && w->ui->shown.active) SetFocus(w->hwnd);
    if (!w->held) SetCapture(w->hwnd);
    w->held |= 1u << button;
    vivid_mouse(w->ui, p);
    if (!w->closed) win_ime_settle(w);
}

static void release(WinWindow *w, VividButton button, POINT at) {
    if (!(w->held & 1u << button)) return;
    const VividArea area = button == VV_PRIMARY ? w->area : VV_AREA_NONE;
    const unsigned before = w->commands;
    VividPointer p = pointer(w, VV_POINTER_UP, at);
    p.button = button;
    p.clicks = w->clicks;
    if (area) w->area = VV_AREA_NONE;
    w->held &= ~(1u << button);
    if (!w->held) ReleaseCapture();
    vivid_mouse(w->ui, p);
    if (!area || w->closed || w->commands != before) return;
    ClientToScreen(w->hwnd, &at);
    if (win_area(w, at) == area)
        win_command(w->app, w->ui, area == VV_AREA_CLOSE ? VV_WINDOW_CLOSE :
            area == VV_AREA_MINIMIZE ? VV_WINDOW_MINIMIZE : VV_WINDOW_ZOOM);
}

void win_release(WinWindow *w) {
    const unsigned held = w->held;
    if (!held) return;
    w->held = 0;
    w->area = VV_AREA_NONE;
    if (GetCapture() == w->hwnd) ReleaseCapture();
    for (int b = VV_PRIMARY; b <= VV_FORWARD; ++b)
        if (held & 1u << b)
            vivid_mouse(w->ui, (VividPointer){.kind = VV_POINTER_UP, .button = (VividButton)b,
                .x = w->ui->pointer.x, .y = -1e6f});
    vivid_leave(w->ui);
}

static float notch(UINT setting, UINT otherwise, float page) {
    UINT lines = otherwise;
    SystemParametersInfoW(setting, 0, &lines, 0);
    return lines == WHEEL_PAGESCROLL ? page * 0.9f : (float)(lines < 100 ? lines : 100) * 16;
}

static void wheel(WinWindow *w, WPARAM wp, LPARAM lp, bool across) {
    POINT at = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    const float turns = (float)GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA;
    ScreenToClient(w->hwnd, &at);
    const VividPointer p = pointer(w, VV_POINTER_MOVE, at);
    VividWheel v = {.x = p.x, .y = p.y, .modifiers = p.modifiers,
        .precise = GET_WHEEL_DELTA_WPARAM(wp) % WHEEL_DELTA != 0};
    if (across) v.dx = turns * notch(SPI_GETWHEELSCROLLCHARS, 3, w->ui->width);
    else v.dy = -turns * notch(SPI_GETWHEELSCROLLLINES, 3, w->ui->height);
    vivid_scroll_with(w->ui, v);
}

bool win_mouse(WinWindow *w, UINT message, WPARAM wp, LPARAM lp, LRESULT *out) {
    const POINT at = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    const VividButton extra = GET_XBUTTON_WPARAM(wp) == XBUTTON1 ? VV_BACK : VV_FORWARD;
    switch (message) {
        case WM_MOUSEACTIVATE: w->waking = !w->ui->shown.active && LOWORD(lp) == HTCLIENT; return false;
        case WM_MOUSEMOVE: win_move(w, at, false); return true;
        case WM_LBUTTONDOWN: win_press(w, VV_PRIMARY, at); return true;
        case WM_RBUTTONDOWN: win_press(w, VV_SECONDARY, at); return true;
        case WM_MBUTTONDOWN: win_press(w, VV_MIDDLE, at); return true;
        case WM_LBUTTONUP: release(w, VV_PRIMARY, at); return true;
        case WM_RBUTTONUP: release(w, VV_SECONDARY, at); return true;
        case WM_MBUTTONUP: release(w, VV_MIDDLE, at); return true;
        case WM_XBUTTONDOWN: win_press(w, extra, at); *out = TRUE; return true;
        case WM_XBUTTONUP: release(w, extra, at); *out = TRUE; return true;
        case WM_MOUSEWHEEL: wheel(w, wp, lp, false); return true;
        case WM_MOUSEHWHEEL: wheel(w, wp, lp, true); *out = TRUE; return true;
        case WM_MOUSELEAVE:
            w->inside = false;
            if (!w->ui->primary_down) vivid_leave(w->ui);
            return true;
        case WM_CAPTURECHANGED:
            if ((HWND)lp != w->hwnd) win_release(w);
            return true;
        case WM_CANCELMODE: win_release(w); return false;
        case WM_SETCURSOR:
            if (LOWORD(lp) != HTCLIENT) return false;
            win_cursor_set(w->ui->cursor);
            *out = TRUE;
            return true;
        default: return false;
    }
}
#else
typedef int vivid_input_win_unused;
#endif
