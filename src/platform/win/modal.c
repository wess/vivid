#if defined(_WIN32)
#include "host.h"

enum { TIMER = 1 };

static void tick(WinApp *app) {
    if (!atomic_load(&app->modal)) return;
    double wait = win_pump(app) - vv_now();
    if (app->stopped) {
        EndMenu();
        if (GetCapture()) SendMessageW(GetCapture(), WM_CANCELMODE, 0, 0);
        return;
    }
    for (unsigned i = 0; i < app->count; ++i) if (app->windows[i]->waiting) wait = fmin(wait, 0.01);
    if (isfinite(wait)) SetTimer(app->service, TIMER, (UINT)fmin(fmax(wait, 0) * 1000 + 1, 1e9), NULL);
    else KillTimer(app->service, TIMER);
}

void win_modal_begin(WinApp *app) {
    if (!atomic_fetch_add(&app->modal, 1)) PostMessageW(app->service, WIN_WAKE, 0, 0);
}

void win_modal_end(WinApp *app) {
    if (atomic_fetch_sub(&app->modal, 1) == 1) KillTimer(app->service, TIMER);
}

LRESULT win_modal(WinApp *app, HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    win_modal_begin(app);
    const LRESULT out = DefWindowProcW(hwnd, message, wp, lp);
    win_modal_end(app);
    return out;
}

static LRESULT CALLBACK service(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    static UINT taskbar;
    if (message == WM_NCCREATE) {
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)((const CREATESTRUCTW *)lp)->lpCreateParams);
        taskbar = RegisterWindowMessageW(L"TaskbarCreated");
    }
    WinApp *app = (WinApp *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (!app) return DefWindowProcW(hwnd, message, wp, lp);
    if (taskbar && message == taskbar) win_tray_refresh(app, true);
    if (win_jump_take(app, message, wp)) return 1;
    switch (message) {
        case WIN_WAKE: case WM_TIMER: tick(app); return 0;
        case WIN_TRAY: win_tray_event(app, wp, lp); return 0;
        case WM_SETTINGCHANGE: case WM_THEMECHANGED:
            /* Another program sends this, so the application hears of it from the loop. */
            app->settings = true;
            win_wake(app);
            break;
        case WM_QUERYENDSESSION: return win_quit(app);
        case WM_ENDSESSION:
            if (wp) app->stopped = true;
            return 0;
        default: break;
    }
    return DefWindowProcW(hwnd, message, wp, lp);
}

/* Broadcasts skip message-only windows, so this is a normal one that never shows. */
bool win_service_open(WinApp *app) {
    const HINSTANCE instance = GetModuleHandleW(NULL);
    const WNDCLASSEXW c = {.cbSize = sizeof(c), .lpfnWndProc = service, .hInstance = instance,
        .lpszClassName = WIN_SERVICE};
    if (!RegisterClassExW(&c) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;
    WCHAR *identity = win_identity(app->main);
    app->service = CreateWindowExW(WS_EX_TOOLWINDOW, c.lpszClassName, identity ? identity : L"", WS_POPUP, 0,
        0, 0, 0, NULL, NULL, instance, app);
    free(identity);
    return app->service != NULL;
}

void win_service_close(WinApp *app) {
    if (!app->service) return;
    SetWindowLongPtrW(app->service, GWLP_USERDATA, 0);
    DestroyWindow(app->service);
    app->service = NULL;
}
#else
typedef int vivid_modal_unused;
#endif
