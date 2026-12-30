#if defined(_WIN32)
#include "host.h"

const WCHAR win_class[] = L"VividWindow";

static void activated(WinWindow *w, bool active) {
    if (w->ui->shown.active == active) return;
    if (!active) win_release(w);
    vv_activate(w->ui, active);
}

static void moved(WinWindow *w, const WINDOWPOS *to) {
    if (!w->ready || w->closed) return;
    win_window_state(w);
    win_webs_moved(w);
    if (to->flags & SWP_SHOWWINDOW) w->hold = 0;
    if ((to->flags & SWP_NOSIZE) && !(to->flags & SWP_FRAMECHANGED)) return;
    w->ui->dirty = true;
    if ((atomic_load(&w->app->modal) || w->opening || w->shrunk) && win_window_visible(w) &&
        vv_d3d_surface_ready(&w->surface, 100))
        win_window_render(w);
}

static void rescaled(WinWindow *w, unsigned dpi, const RECT *to) {
    w->dpi = dpi;
    w->ui->dirty = true;
    SetWindowPos(w->hwnd, NULL, to->left, to->top, to->right - to->left, to->bottom - to->top,
        SWP_NOZORDER | SWP_NOACTIVATE);
}

static void destroyed(WinWindow *w) {
    SetWindowLongPtrW(w->hwnd, GWLP_USERDATA, 0);
    w->hwnd = NULL;
    w->closed = true;
    win_wake(w->app);
}

static LRESULT CALLBACK proc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    LRESULT out = 0;
    if (message == WM_NCCREATE) {
        WinWindow *made = ((const CREATESTRUCTW *)lp)->lpCreateParams;
        made->hwnd = hwnd;
        made->dpi = GetDpiForWindow(hwnd);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)made);
    }
    WinWindow *w = (WinWindow *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (!w) return DefWindowProcW(hwnd, message, wp, lp);
    WinApp *app = w->app; /* The window may be gone after the default handler. */
    if (win_frame(w, message, wp, lp, &out)) return out;
    switch (message) {
        case WM_NCDESTROY: destroyed(w); break;
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: ValidateRect(hwnd, NULL); return 0;
        case WM_CLOSE: win_window_ask(w); win_wake(app); return 0;
        case WM_QUERYENDSESSION: return TRUE;
        case WM_WINDOWPOSCHANGED: moved(w, (const WINDOWPOS *)lp); return 0;
        case WM_SHOWWINDOW:
            if (wp && w->shrunk && vv_d3d_surface_ready(&w->surface, 100)) win_window_render(w);
            break;
        case WM_DPICHANGED: rescaled(w, HIWORD(wp), (const RECT *)lp); return 0;
        case WM_DISPLAYCHANGE: w->ui->dirty = true; break;
        case WM_SYSCOMMAND:
            if ((wp & 0xfff0) == SC_KEYMENU && lp != ' ') return 0;
            if ((wp & 0xfff0) == SC_MOVE && w->ui->app.no_move) return 0;
            if ((wp & 0xfff0) == SC_MOVE || (wp & 0xfff0) == SC_SIZE) win_release(w);
            return win_modal(app, hwnd, message, wp, lp);
        case WM_NCLBUTTONDOWN: case WM_NCRBUTTONDOWN: case WM_NCRBUTTONUP: case WM_CONTEXTMENU:
            return win_modal(app, hwnd, message, wp, lp);
        default: break;
    }
    if (w->closed) return DefWindowProcW(hwnd, message, wp, lp);
    if (message == WM_ACTIVATE) {
        const bool active = LOWORD(wp) != WA_INACTIVE && !HIWORD(wp);
        if (!active) win_webs_focus(w, true);
        activated(w, active);
    }
    if (message == WM_SETFOCUS) win_webs_focus(w, false);
    if (win_mouse(w, message, wp, lp, &out) || win_ime(w, message, wp, lp, &out)) return out;
    if (win_type(w, message, wp, lp)) return 0;
    return DefWindowProcW(hwnd, message, wp, lp);
}

static BOOL CALLBACK first(HMODULE module, LPCWSTR type, LPWSTR name, LONG_PTR out) {
    (void)type;
    *(HICON *)out = LoadIconW(module, name);
    return FALSE;
}

bool win_class_open(void) {
    const HINSTANCE instance = GetModuleHandleW(NULL);
    HICON icon = NULL;
    EnumResourceNamesW(instance, (LPCWSTR)RT_GROUP_ICON, first, (LONG_PTR)&icon);
    const WNDCLASSEXW c = {.cbSize = sizeof(c), .lpfnWndProc = proc, .hInstance = instance,
        .hIcon = icon ? icon : LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION), .lpszClassName = win_class};
    return RegisterClassExW(&c) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}
#else
typedef int vivid_proc_unused;
#endif
