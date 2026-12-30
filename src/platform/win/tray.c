#if defined(_WIN32)
#include "host.h"

#include <shellapi.h>
#include <windowsx.h>

struct WinTray {
    NOTIFYICONDATAW data;
    WinMenu menu;
    unsigned action, width, height;
    bool tint, shown, open;
    uint8_t *rgba;
};

static HICON icon(const WinTray *t) {
    const int w = (int)t->width, h = (int)t->height;
    const BITMAPV5HEADER head = {.bV5Size = sizeof(head), .bV5Width = w, .bV5Height = -h, .bV5Planes = 1,
        .bV5BitCount = 32, .bV5Compression = BI_BITFIELDS, .bV5RedMask = 0xff0000, .bV5GreenMask = 0xff00,
        .bV5BlueMask = 0xff, .bV5AlphaMask = 0xff000000};
    uint8_t *to = NULL;
    const HBITMAP color = t->rgba ? CreateDIBSection(NULL, (const BITMAPINFO *)&head, DIB_RGB_COLORS,
        (void **)&to, NULL, 0) : NULL;
    const HBITMAP mask = color ? CreateBitmap(w, h, 1, 1, NULL) : NULL;
    HICON out = NULL;
    if (color && mask) {
        const uint8_t ink = win_light_taskbar() ? 0 : 255;
        for (size_t i = 0; i < (size_t)w * (size_t)h * 4; i += 4)
            for (unsigned c = 0; c < 4; ++c)
                to[i + c] = t->tint && c < 3 ? ink : t->rgba[i + (c < 3 ? 2 - c : 3)];
        ICONINFO info = {.fIcon = TRUE, .hbmMask = mask, .hbmColor = color};
        out = CreateIconIndirect(&info);
    }
    if (mask) DeleteObject(mask);
    if (color) DeleteObject(color);
    return out;
}

static HICON window_icon(const WinApp *app) {
    for (unsigned i = 0; i < app->count; ++i)
        if (app->windows[i]->hwnd) return (HICON)GetClassLongPtrW(app->windows[i]->hwnd, GCLP_HICON);
    return LoadIconW(NULL, (LPCWSTR)IDI_APPLICATION);
}

static bool put(WinApp *app) {
    WinTray *t = app->tray;
    const HICON own = icon(t);
    t->data.hIcon = own ? own : window_icon(app);
    const bool added = !t->shown;
    t->shown = Shell_NotifyIconW(added ? NIM_ADD : NIM_MODIFY, &t->data) != 0;
    if (t->shown && added) Shell_NotifyIconW(NIM_SETVERSION, &t->data);
    if (own) DestroyIcon(own);
    t->data.hIcon = NULL;
    return t->shown;
}

void win_tray_close(WinApp *app) {
    WinTray *t = app->tray;
    if (!t) return;
    if (t->shown) Shell_NotifyIconW(NIM_DELETE, &t->data);
    win_menu_close(&t->menu);
    free(t->rgba);
    free(t);
    app->tray = NULL;
}

void win_tray_refresh(WinApp *app, bool lost) {
    if (!app->tray) return;
    if (lost) app->tray->shown = false;
    if (lost || app->tray->tint) put(app);
}

bool win_tray(void *data, Vivid *ui, const VividTray *from) {
    WinApp *app = data;
    (void)ui;
    if (!from) { win_tray_close(app); return true; }
    if (from->rgba && (!from->width || !from->height || from->width > 1024 || from->height > 1024))
        return false;
    const size_t bytes = from->rgba ? (size_t)from->width * from->height * 4 : 0;
    uint8_t *rgba = bytes ? malloc(bytes) : NULL;
    WinMenu menu = {0};
    if ((bytes && !rgba) || (from->count && !win_menu_open(&menu, from->items, from->count)) ||
        (!app->tray && !(app->tray = calloc(1, sizeof(*app->tray))))) {
        win_menu_close(&menu);
        free(rgba);
        return false;
    }
    WinTray *t = app->tray;
    if (bytes) memcpy(rgba, from->rgba, bytes);
    win_menu_close(&t->menu);
    free(t->rgba);
    t->menu = menu;
    t->open = false;
    t->rgba = rgba;
    t->width = from->width;
    t->height = from->height;
    t->tint = from->template_icon;
    t->action = from->action;
    t->data = (NOTIFYICONDATAW){.cbSize = sizeof(t->data), .hWnd = app->service, .uID = 1,
        .uCallbackMessage = WIN_TRAY, .uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP,
        .uVersion = NOTIFYICON_VERSION_4};
    WCHAR *tip = win_wide(from->tooltip ? from->tooltip : from->title ? from->title : app->main->app.title);
    if (tip) lstrcpynW(t->data.szTip, tip, sizeof(t->data.szTip) / sizeof(*t->data.szTip));
    free(tip);
    return put(app);
}

void win_tray_event(WinApp *app, WPARAM wp, LPARAM lp) {
    const UINT what = LOWORD(lp);
    if (!app->tray || (what != NIN_SELECT && what != NIN_KEYSELECT && what != WM_CONTEXTMENU)) return;
    if (!app->tray->menu.menu) {
        Vivid *ui = win_front(app);
        if (ui && what != WM_CONTEXTMENU) vivid_invoke(ui, app->tray->action);
        return;
    }
    WinMenu menu = app->tray->menu;
    app->tray->menu = (WinMenu){0};
    app->tray->open = true;
    win_menu_check(&menu, win_front(app));
    SetForegroundWindow(app->service); /* Without this, a click elsewhere leaves the menu open. */
    win_modal_begin(app);
    const int id = TrackPopupMenuEx(menu.menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON |
        (GetSystemMetrics(SM_MENUDROPALIGNMENT) ? TPM_RIGHTALIGN : TPM_LEFTALIGN), GET_X_LPARAM(wp),
        GET_Y_LPARAM(wp), app->service, NULL);
    win_modal_end(app);
    PostMessageW(app->service, WM_NULL, 0, 0);
    if (!app->stopped) win_menu_run(app, &menu, (unsigned)id);
    if (app->tray && app->tray->open) { app->tray->menu = menu; app->tray->open = false; }
    else win_menu_close(&menu);
}
#else
typedef int vivid_tray_unused;
#endif
