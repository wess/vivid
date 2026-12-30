#if defined(_WIN32)
#include "host.h"

void win_fullscreen(WinWindow *w, bool on) {
    MONITORINFO info = {.cbSize = sizeof(info)};
    if (w->fullscreen == on) return;
    const LONG_PTR seen = GetWindowLongPtrW(w->hwnd, GWL_STYLE) & WS_VISIBLE;
    const UINT flags = SWP_NOOWNERZORDER | SWP_FRAMECHANGED;
    if (on) {
        w->placement.length = sizeof(w->placement);
        if (!GetWindowPlacement(w->hwnd, &w->placement) ||
            !GetMonitorInfoW(MonitorFromWindow(w->hwnd, MONITOR_DEFAULTTONEAREST), &info)) return;
        w->fullscreen = true;
        SetWindowLongPtrW(w->hwnd, GWL_STYLE, (LONG_PTR)WS_POPUP | seen);
        const RECT r = info.rcMonitor;
        SetWindowPos(w->hwnd, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, flags);
    } else {
        w->fullscreen = false;
        SetWindowLongPtrW(w->hwnd, GWL_STYLE, (LONG_PTR)w->style | seen);
        if (!seen) w->placement.showCmd = SW_HIDE;
        SetWindowPlacement(w->hwnd, &w->placement);
        SetWindowPos(w->hwnd, NULL, 0, 0, 0, 0, flags | SWP_NOMOVE | SWP_NOSIZE |
            SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

static void forward(WinWindow *w) {
    ShowWindow(w->hwnd, IsIconic(w->hwnd) ? SW_RESTORE : SW_SHOW);
    BringWindowToTop(w->hwnd);
    SetForegroundWindow(w->hwnd);
    w->ui->dirty = true;
}

static bool take(WinWindow *w, WPARAM command) {
    const int button = GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON;
    if (!(GetAsyncKeyState(button) & 0x8000)) return false;
    return PostMessageW(w->hwnd, WM_SYSCOMMAND, command, 0) != 0;
}

bool win_command(void *data, Vivid *ui, VividCommand command) {
    WinApp *app = data;
    if (command == VV_APP_QUIT) { app->quitting = true; win_wake(app); return true; }
    if (command == VV_WINDOW_CHARACTERS) return win_characters();
    WinWindow *w = win_find(app, ui);
    if (!w) return false;
    w->commands++;
    switch (command) {
        case VV_WINDOW_CLOSE: win_window_ask(w); win_wake(app); return true;
        case VV_WINDOW_HIDE: ShowWindow(w->hwnd, SW_HIDE); break;
        case VV_WINDOW_SHOW: case VV_WINDOW_RAISE: forward(w); break;
        case VV_WINDOW_MINIMIZE: ShowWindow(w->hwnd, SW_MINIMIZE); break;
        case VV_WINDOW_ZOOM:
            if (w->fullscreen || ui->app.fixed_size) return false;
            ShowWindow(w->hwnd, IsZoomed(w->hwnd) ? SW_RESTORE : SW_MAXIMIZE);
            break;
        case VV_WINDOW_FULLSCREEN: win_fullscreen(w, !w->fullscreen); break;
        case VV_WINDOW_DRAG: return take(w, SC_MOVE | HTCAPTION);
        default: return false;
    }
    win_window_state(w);
    win_wake(app);
    return true;
}

bool win_grip(void *data, Vivid *ui, unsigned edges) {
    static const unsigned char sides[16] = {
        [VV_EDGE_LEFT] = WMSZ_LEFT, [VV_EDGE_RIGHT] = WMSZ_RIGHT, [VV_EDGE_TOP] = WMSZ_TOP,
        [VV_EDGE_BOTTOM] = WMSZ_BOTTOM, [VV_EDGE_TOP | VV_EDGE_LEFT] = WMSZ_TOPLEFT,
        [VV_EDGE_TOP | VV_EDGE_RIGHT] = WMSZ_TOPRIGHT, [VV_EDGE_BOTTOM | VV_EDGE_LEFT] = WMSZ_BOTTOMLEFT,
        [VV_EDGE_BOTTOM | VV_EDGE_RIGHT] = WMSZ_BOTTOMRIGHT,
    };
    WinWindow *w = win_find(data, ui);
    return w && edges < 16 && sides[edges] && !w->fullscreen && !IsZoomed(w->hwnd) &&
        take(w, SC_SIZE | sides[edges]);
}

bool win_place(void *data, Vivid *ui, const VividRect *frame, bool move, bool resize) {
    WinWindow *w = win_find(data, ui);
    if (!w || w->fullscreen) return false;
    if (IsZoomed(w->hwnd)) ShowWindow(w->hwnd, SW_RESTORE);
    const UINT flags = SWP_NOZORDER | SWP_NOACTIVATE;
    if (move) {
        unsigned dpi;
        const RECT to = win_pixels((VividRect){frame->x, frame->y, 1, 1}, &dpi);
        SetWindowPos(w->hwnd, NULL, to.left, to.top, 0, 0, flags | SWP_NOSIZE);
    }
    if (resize) {
        const RECT edge = win_margins(w, w->dpi);
        const float scale = (float)w->dpi / USER_DEFAULT_SCREEN_DPI;
        SetWindowPos(w->hwnd, NULL, 0, 0, (int)lroundf(frame->w * scale) + edge.left + edge.right,
                     (int)lroundf(frame->h * scale) + edge.top + edge.bottom, flags | SWP_NOMOVE);
    }
    win_window_state(w);
    return true;
}

bool win_title(void *data, Vivid *ui, const char *title) {
    const WinWindow *w = win_find(data, ui);
    WCHAR *text = w ? win_wide(title) : NULL;
    const bool ok = text && SetWindowTextW(w->hwnd, text);
    free(text);
    return ok;
}
#else
typedef int vivid_command_unused;
#endif
