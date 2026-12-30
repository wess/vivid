#if defined(_WIN32)
#include "host.h"

#include <ole2.h>
#include <shobjidl.h>

WinWindow *win_find(const WinApp *app, const Vivid *ui) {
    for (unsigned i = 0; ui && i < app->count; ++i)
        if (app->windows[i]->ui == ui && !app->windows[i]->closed) return app->windows[i];
    return NULL;
}

Vivid *win_front(const WinApp *app) {
    const HWND active = GetActiveWindow();
    Vivid *first = NULL;
    for (unsigned i = 0; i < app->count; ++i) {
        const WinWindow *w = app->windows[i];
        if (w->closed) continue;
        if (w->hwnd == active) return w->ui;
        if (!first) first = w->ui;
    }
    return first;
}

void win_wake(void *data) {
    WinApp *app = data;
    SetEvent(app->wake);
    /* A loop that the system runs only sees messages. */
    if (atomic_load(&app->modal)) PostMessageW(app->service, WIN_WAKE, 0, 0);
}

bool win_quit(WinApp *app) {
    uint64_t at = 0;
    const uint64_t last = app->hub->opened;
    /* A handler may run a loop of its own, in which windows go away. */
    for (Vivid *ui; (ui = vv_window_after(app->hub, &at, last));) {
        if (!win_find(app, ui)) continue;
        ui->keep_open = false;
        vv_app_event(ui, (VividEvent){.kind = VV_QUIT});
        if (ui->keep_open) return false;
    }
    return true;
}

static void sweep(WinApp *app) {
    for (unsigned i = 0; i < app->count;) {
        WinWindow *w = app->windows[i];
        if (!w->closed || vv_busy(w->ui)) { ++i; continue; } /* Its handler may be running this loop. */
        memmove(app->windows + i, app->windows + i + 1, (--app->count - i) * sizeof(*app->windows));
        Vivid *ui = w->ui;
        win_window_close(w);
        ui->shown = (VividWindowState){.hidden = true};
        if (ui != app->main) vivid_destroy(ui);
    }
}

static double turn(WinApp *app, WinWindow *w) {
    w->waiting = false;
    if (w->closed) return INFINITY;
    vivid_poll(w->ui, vv_now());
    if (w->closed) return INFINITY;
    double next = INFINITY;
    if ((app->limit || vivid_changed(w->ui)) && win_window_visible(w)) {
        if (vv_now() >= w->hold && vv_d3d_surface_ready(&w->surface, 0)) win_window_render(w);
        if (app->limit && app->frames >= app->limit) app->stopped = true;
        if (vv_now() < w->hold) next = w->hold;
        else w->waiting = app->limit || vivid_changed(w->ui);
    } else win_window_shrink(w);
    return w->closed ? INFINITY : fmin(next, vivid_deadline(w->ui));
}

double win_pump(WinApp *app) {
    double next = INFINITY;
    if (app->pumping || app->stopped) return next;
    app->pumping = true;
    if (app->settings) { app->settings = false; win_theme_read(app); }
    win_asks(app);
    win_jump_run(app);
    if (app->quitting) {
        app->quitting = false;
        app->stopped = win_quit(app);
    }
    for (unsigned i = 0; i < app->count && !app->stopped; ++i) next = fmin(next, turn(app, app->windows[i]));
    sweep(app);
    if (!app->count) app->stopped = true;
    app->pumping = false;
    return next;
}

static void rest(const WinApp *app, double next) {
    HANDLE handles[MAXIMUM_WAIT_OBJECTS - 1] = {app->wake};
    WinWindow *owners[MAXIMUM_WAIT_OBJECTS - 1] = {NULL};
    DWORD count = 1;
    for (unsigned i = 0; i < app->count && count < MAXIMUM_WAIT_OBJECTS - 1; ++i) {
        WinWindow *w = app->windows[i];
        if (!w->waiting || w->surface.idle || !w->surface.ready) continue;
        owners[count] = w;
        handles[count++] = w->surface.ready;
    }
    const double left = next - vv_now();
    const DWORD wait = !isfinite(next) ? INFINITE : left <= 0 ? 0 : (DWORD)fmin(ceil(left * 1000), 1e9);
    const DWORD got = MsgWaitForMultipleObjectsEx(count, handles, wait, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    /* The wait used up the signal. */
    if (got > WAIT_OBJECT_0 && got < WAIT_OBJECT_0 + count) owners[got - WAIT_OBJECT_0]->surface.idle = true;
    if (got == WAIT_FAILED) Sleep(10);
}

static void loop(WinApp *app) {
    MSG m;
    while (!app->stopped) {
        /* A flood of messages must not keep a frame waiting. */
        for (unsigned i = 0; i < 64 && PeekMessageW(&m, NULL, 0, 0, PM_REMOVE); ++i) {
            if (m.message == WM_QUIT) { app->quitting = true; continue; }
            if (win_key(app, &m)) continue;
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        const double next = win_pump(app);
        if (!app->stopped) rest(app, next);
    }
}

static Vivid *window_open(void *data, Vivid *parent, const VividApp *config, void *state) {
    WinApp *app = data;
    Vivid *ui = app->stopped ? NULL : vv_window(app->hub, config, state);
    if (!ui || win_window_open(app, ui, win_find(app, parent))) return ui;
    vivid_destroy(ui);
    return NULL;
}

static void close_app(void *data) {
    WinApp *app = data;
    CloseHandle(app->wake);
    free(app->windows);
    free(app);
}

static const VvHost host = {
    .close = close_app, .wake = win_wake, .clipboard_set = win_clipboard_set, .clipboard = win_clipboard,
    .clipboard_set_secret = win_clipboard_set_secret, .clipboard_set_image = win_clipboard_set_image,
    .clipboard_image = win_clipboard_image, .open = win_open, .pick = win_pick, .prompt = win_prompt,
    .dock_menu = win_dock_menu, .recent = win_recent, .tray = win_tray, .secret_set = win_secret_set,
    .secret = win_secret, .secret_delete = win_secret_delete, .window_open = window_open,
    .window = win_command, .window_grip = win_grip, .window_frame = win_place, .title = win_title,
    .displays = win_displays, .cursor = win_cursor, .input_moved = win_caret, .app_path = win_app_path,
    .helper = win_helper, .gpu = win_gpu, .windows = win_windows, .window_native = win_window_native,
    .window_display = win_window_display, .window_backdrop = win_window_backdrop,
    .clipboard_set_with = win_clipboard_set_with, .clipboard_metadata = win_clipboard_metadata,
    .clipboard_files = win_clipboard_files, .clipboard_set_picture = win_clipboard_set_picture,
    .clipboard_picture = win_clipboard_picture, .web = &win_web, .capture = &win_capture,
    .keyboard = win_keyboard, .key_at = win_key_at,
};

static void CALLBACK shown(HWINEVENTHOOK hook, DWORD event, HWND hwnd, LONG object, LONG child,
                           DWORD thread, DWORD time) {
    (void)hook; (void)event; (void)hwnd; (void)object; (void)child; (void)thread; (void)time;
}

static bool begin(WinApp *app) {
    typedef BOOL (WINAPI *Aware)(DPI_AWARENESS_CONTEXT);
    const Aware aware = WIN_LOAD(Aware, L"user32.dll", "SetProcessDpiAwarenessContext");
    if (aware) aware(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WCHAR *id = win_wide(app->main->app.id);
    if (id) SetCurrentProcessExplicitAppUserModelID(id);
    free(id);
    app->ole = SUCCEEDED(OleInitialize(NULL));
    app->hook = SetWinEventHook(EVENT_OBJECT_UNCLOAKED, EVENT_OBJECT_UNCLOAKED, NULL, shown,
                                GetCurrentProcessId(), 0, WINEVENT_OUTOFCONTEXT);
    return win_class_open() && win_service_open(app) && vv_d3d_open(&app->gpu);
}

static void finish(WinApp *app) {
    for (unsigned i = 0; i < app->count; ++i) app->windows[i]->closed = true;
    sweep(app);
    win_engine_close(app);
    win_tray_close(app);
    free(app->jump);
    app->jump = NULL;
    vv_d3d_close(&app->gpu);
    if (app->hook) UnhookWinEvent(app->hook);
    win_service_close(app);
    if (app->ole) OleUninitialize();
}

int vv_native(Vivid *ui, unsigned limit) {
    if (ui->hub->launch && win_jump_send(ui, ui->hub->launch)) return 0;
    WinApp *app = calloc(1, sizeof(*app));
    const HANDLE wake = app ? CreateEventW(NULL, FALSE, FALSE, NULL) : NULL;
    if (!wake) { free(app); return 1; }
    app->hub = ui->hub;
    app->main = ui;
    app->limit = limit;
    app->wake = wake;
    app->layout = GetKeyboardLayout(0);
    vv_adopt(ui->hub, &host, app);
    bool ok = begin(app);
    if (ok) {
        ui->hub->keep_pixels = false;
        win_theme_read(app);
        ok = win_window_open(app, ui, NULL) != NULL;
        if (!ok) fputs("Cannot open a window\n", stderr);
    }
    if (ok) loop(app);
    finish(app);
    const int result = ok ? app->result : 1;
    if (!limit || result) return result;
    if (vivid_stats(ui).overflow || app->frames < limit) return 1;
    fprintf(stderr, "%s submitted %u frames\n", vivid_backend(), app->frames);
    return 0;
}
#else
typedef int vivid_app_win_unused;
#endif
