#if defined(_WIN32)
#include "host.h"

enum { DARK_OLD = 19, DARK = 20, BACKDROP = 38, PLAIN = 1, ACRYLIC = 3 };

static bool light(const WCHAR *name) {
    DWORD value = 1, size = sizeof(value);
    const LSTATUS status = RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", name,
        RRF_RT_REG_DWORD, NULL, &value, &size);
    return status != ERROR_SUCCESS || value;
}

bool win_light_taskbar(void) { return light(L"SystemUsesLightTheme"); }

/* The first version of Windows 11 that takes the backdrop as a window attribute. */
bool win_blurs(void) {
    typedef LONG (WINAPI *Version)(OSVERSIONINFOW *);
    const Version version = WIN_LOAD(Version, L"ntdll.dll", "RtlGetVersion");
    OSVERSIONINFOW v = {.dwOSVersionInfoSize = sizeof(v)};
    return version && !version(&v) && v.dwBuildNumber >= 22621;
}

static void title_bar(const WinWindow *w) {
    const BOOL dark = w->app->hub->dark;
    if (FAILED(DwmSetWindowAttribute(w->hwnd, DARK, &dark, sizeof(dark))))
        DwmSetWindowAttribute(w->hwnd, DARK_OLD, &dark, sizeof(dark));
}

static bool scrollbars_hide(void) {
    DWORD value = 1, size = sizeof(value);
    const LSTATUS status = RegGetValueW(HKEY_CURRENT_USER, L"Control Panel\\Accessibility",
        L"DynamicScrollbars", RRF_RT_REG_DWORD, NULL, &value, &size);
    return status != ERROR_SUCCESS || value;
}

void win_theme_apply(const WinWindow *w) {
    const VividApp *a = &w->ui->app;
    title_bar(w);
    if (w->surface.layer && a->backdrop == VV_BACKDROP_BLURRED) {
        const int kind = ACRYLIC;
        const MARGINS all = {-1, -1, -1, -1};
        DwmExtendFrameIntoClientArea(w->hwnd, &all);
        DwmSetWindowAttribute(w->hwnd, BACKDROP, &kind, sizeof(kind));
    } else if (!w->surface.layer && (a->frame == VV_FRAME_NONE || a->kind == VV_WINDOW_POPUP)) {
        /* One pixel of system frame, which the content covers, gives the window a shadow. */
        const int policy = DWMNCRP_ENABLED;
        const MARGINS one = {0, 0, 0, 1};
        DwmSetWindowAttribute(w->hwnd, DWMWA_NCRENDERING_POLICY, &policy, sizeof(policy));
        DwmExtendFrameIntoClientArea(w->hwnd, &one);
    }
}

void win_theme_read(WinApp *app) {
    BOOL moves = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &moves, 0);
    if (app->count) vv_scrollbars(app->hub, scrollbars_hide());
    else app->hub->scrollbars_hide = scrollbars_hide();
    if (app->hub->reduced_motion != !moves) {
        app->hub->reduced_motion = !moves;
        vv_dirty_all(app->hub);
    }
    const bool dark = !light(L"AppsUseLightTheme");
    if (!app->count) app->hub->dark = dark;
    if (app->hub->dark == dark) return;
    vv_appearance(app->hub, dark);
    for (unsigned i = 0; i < app->count; ++i) if (!app->windows[i]->closed) title_bar(app->windows[i]);
    win_tray_refresh(app, false);
}

bool win_window_backdrop(void *data, Vivid *ui) {
    WinWindow *w = win_find(data, ui);
    const VividBackdrop kind = ui->app.backdrop;
    if (!w || (!w->surface.layer && kind != VV_BACKDROP_OPAQUE) ||
            (kind == VV_BACKDROP_BLURRED && !win_blurs())) return false;
    if (w->surface.layer && kind != VV_BACKDROP_BLURRED) {
        const int plain = PLAIN;
        const MARGINS none = {0};
        DwmSetWindowAttribute(w->hwnd, BACKDROP, &plain, sizeof(plain));
        DwmExtendFrameIntoClientArea(w->hwnd, &none);
    }
    win_theme_apply(w);
    if (!w->surface.layer) {
        const DXGI_RGBA back = {ui->app.clear.r, ui->app.clear.g, ui->app.clear.b, 1};
        IDXGISwapChain3_SetBackgroundColor(w->surface.chain, &back);
    }
    win_wake(data);
    return true;
}
#else
typedef int vivid_theme_win_unused;
#endif
