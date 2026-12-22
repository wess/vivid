#if defined(_WIN32)
#define _WIN32_WINNT 0x0a00
#include "../gpu/d3d.h"
#include <windowsx.h>

typedef struct {
    Vivid *ui;
    HWND window;
    unsigned width, height, dpi;
    WCHAR surrogate;
    bool done, minimized, mouse_tracking;
} Host;

static VividKeyboardKey keyboard(WPARAM key) {
    switch (key) {
        case VK_TAB: return VV_TAB;
        case VK_RETURN: return VV_ENTER;
        case VK_SPACE: return VV_SPACE;
        case VK_ESCAPE: return VV_ESCAPE;
        case VK_BACK: return VV_BACKSPACE;
        case VK_DELETE: return VV_DELETE;
        case VK_LEFT: return VV_LEFT;
        case VK_RIGHT: return VV_RIGHT;
        case VK_UP: return VV_UP;
        case VK_DOWN: return VV_DOWN;
        case VK_HOME: return VV_HOME;
        case VK_END: return VV_END;
        default: return 0;
    }
}

static void text(Host *h, WCHAR ch) {
    if (ch >= 0xd800 && ch <= 0xdbff) { h->surrogate = ch; return; }
    WCHAR chars[2] = {ch, 0};
    int count = 1;
    if (h->surrogate && ch >= 0xdc00 && ch <= 0xdfff) {
        chars[0] = h->surrogate; chars[1] = ch; count = 2;
    }
    h->surrogate = 0;
    if (ch < 32 || ch == 127) return;
    char utf8[8];
    const int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, chars, count,
                                           utf8, sizeof(utf8) - 1, NULL, NULL);
    if (bytes > 0) { utf8[bytes] = 0; vivid_text(h->ui, utf8); }
}

static LRESULT CALLBACK dispatch(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    if (message == WM_NCCREATE) {
        const CREATESTRUCTW *create = (const CREATESTRUCTW *)lp;
        SetWindowLongPtrW(window, GWLP_USERDATA, (LONG_PTR)create->lpCreateParams);
    }
    Host *h = (Host *)GetWindowLongPtrW(window, GWLP_USERDATA);
    if (!h) return DefWindowProcW(window, message, wp, lp);
    Vivid *ui = h->ui;
    const float scale = (float)h->dpi / 96;
    switch (message) {
        case WM_CLOSE: h->done = true; return 0;
        case WM_DESTROY: h->done = true; return 0;
        case WM_SIZE:
            h->width = LOWORD(lp); h->height = HIWORD(lp);
            h->minimized = wp == SIZE_MINIMIZED;
            ui->dirty = true;
            return 0;
        case WM_DPICHANGED: {
            h->dpi = HIWORD(wp);
            const RECT *r = (const RECT *)lp;
            SetWindowPos(window, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            ui->dirty = true;
            return 0;
        }
        case WM_GETMINMAXINFO: {
            MINMAXINFO *m = (MINMAXINFO *)lp;
            m->ptMinTrackSize = (POINT){(LONG)(480 * scale), (LONG)(360 * scale)};
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT paint;
            BeginPaint(window, &paint);
            EndPaint(window, &paint);
            ui->dirty = true;
            return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_MOUSEMOVE: {
            if (message == WM_LBUTTONDOWN) SetCapture(window);
            if (message == WM_MOUSEMOVE && !h->mouse_tracking) {
                TRACKMOUSEEVENT tracking = {sizeof(tracking), TME_LEAVE, window, 0};
                h->mouse_tracking = TrackMouseEvent(&tracking) != 0;
            }
            vivid_pointer(ui, (float)GET_X_LPARAM(lp) / scale, (float)GET_Y_LPARAM(lp) / scale,
                          message == WM_LBUTTONDOWN ? 1 : message == WM_LBUTTONUP ? 0 : -1);
            if (message == WM_LBUTTONUP && GetCapture() == window) ReleaseCapture();
            return 0;
        }
        case WM_MOUSELEAVE:
            h->mouse_tracking = false;
            if (GetCapture() != window) vivid_pointer(ui, -1, -1, -1);
            return 0;
        case WM_CAPTURECHANGED:
        case WM_KILLFOCUS: ui->capture = 0; return 0;
        case WM_MOUSEWHEEL: {
            POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ScreenToClient(window, &p);
            vivid_wheel(ui, (float)p.x / scale, (float)p.y / scale, -GET_WHEEL_DELTA_WPARAM(wp) / 3.0f);
            return 0;
        }
        case WM_KEYDOWN: {
            const unsigned modifiers = (GetKeyState(VK_SHIFT) < 0 ? VV_SHIFT : 0) |
                (GetKeyState(VK_CONTROL) < 0 ? VV_CONTROL : 0) | (GetKeyState(VK_MENU) < 0 ? VV_ALT : 0);
            const VividKeyboardKey k = keyboard(wp);
            if (k) vivid_keyboard(ui, k, modifiers);
            return 0;
        }
        case WM_CHAR: text(h, (WCHAR)wp); return 0;
        default: return DefWindowProcW(window, message, wp, lp);
    }
}

const char *vivid_backend(void) { return "Direct3D 12"; }

int vv_native(Vivid *ui, unsigned limit) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HINSTANCE module = GetModuleHandleW(NULL);
    const WCHAR *class_name = L"Vivid.NativeWindow";
    const WNDCLASSW cls = {.lpfnWndProc = dispatch, .hInstance = module, .lpszClassName = class_name,
                           .hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512))};
    if (!RegisterClassW(&cls) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return 1;
    Host host = {.ui = ui, .width = ui->app.width ? ui->app.width : 1024,
                 .height = ui->app.height ? ui->app.height : 720, .dpi = GetDpiForSystem()};
    if (!host.dpi) host.dpi = 96;
    const DWORD style = WS_OVERLAPPEDWINDOW;
    RECT rect = {0, 0, MulDiv((int)host.width, (int)host.dpi, 96),
                       MulDiv((int)host.height, (int)host.dpi, 96)};
    AdjustWindowRectExForDpi(&rect, style, FALSE, 0, host.dpi);
    int width = rect.right - rect.left, height = rect.bottom - rect.top;
    int x = CW_USEDEFAULT, y = CW_USEDEFAULT;
    RECT work;
    if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0)) {
        const int available_w = work.right - work.left, available_h = work.bottom - work.top;
        if (available_w > 0 && available_h > 0) {
            if (width > available_w) width = available_w;
            if (height > available_h) height = available_h;
            x = work.left + (available_w - width) / 2;
            y = work.top + (available_h - height) / 2;
        }
    }
    WCHAR title[256] = L"Vivid";
    const char *name = ui->app.title ? ui->app.title : "Vivid";
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name, -1, title, 256)) wcscpy(title, L"Vivid");
    host.window = CreateWindowExW(0, class_name, title, style, x, y, width, height,
                                  NULL, NULL, module, &host);
    if (!host.window) return 1;
    host.dpi = GetDpiForWindow(host.window);
    if (!host.dpi) host.dpi = 96;
    GetClientRect(host.window, &rect);
    host.width = (unsigned)rect.right; host.height = (unsigned)rect.bottom;
    VvD3d *d = vv_d3d_open(host.window, ui->app.instances);
    if (!d) { fputs("Cannot initialize Direct3D 12\n", stderr); DestroyWindow(host.window); return 1; }
    ShowWindow(host.window, SW_SHOW);
    unsigned frames = 0;
    int result = 0;
    while (!host.done && !result && (!limit || frames < limit)) {
        MSG message;
        for (unsigned i = 0; i < 128 && PeekMessageW(&message, NULL, 0, 0, PM_REMOVE); ++i) {
            if (message.message == WM_QUIT) { host.done = true; break; }
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if (host.done) break;
        if (!host.minimized && host.width && host.height && (limit || vivid_changed(ui))) {
            const float scale = (float)host.dpi / 96;
            vivid_frame(ui, (float)host.width / scale, (float)host.height / scale, scale, vv_now());
            const int drew = vv_d3d_draw(d, ui, host.width, host.height);
            if (drew < 0) result = 1;
            else if (drew) frames++;
            else ui->dirty = true;
        }
        if (result || (limit && frames >= limit)) break;
        const bool busy = !host.minimized && (limit || vivid_changed(ui));
        if (MsgWaitForMultipleObjectsEx(0, NULL, busy ? 8 : INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE) == WAIT_FAILED)
            result = 1;
    }
    const bool software = vv_d3d_software(d);
    vv_d3d_close(d);
    DestroyWindow(host.window);
    UnregisterClassW(class_name, module);
    if (result) fputs("Direct3D 12 presentation failed\n", stderr);
    else if (limit && (frames != limit || vivid_stats(ui).overflow)) result = 1;
    else if (limit) fprintf(stderr, "%s%s submitted %u frames\n", vivid_backend(), software ? " (WARP)" : "", frames);
    return result;
}
#else
typedef int vivid_win_unused;
#endif
