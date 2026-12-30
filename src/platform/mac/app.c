#if defined(__APPLE__)
#define _DARWIN_C_SOURCE 1
#include "host.h"

#include <dlfcn.h>
#include "../../task/thread.h"

static MacApp *current;

const char *vivid_backend(void) { return "Metal"; }

MacApp *mac_current(void) { return current; }

MacWindow *mac_find(const MacApp *app, const Vivid *ui) {
    for (unsigned i = 0; ui && i < app->count; ++i) if (app->windows[i]->ui == ui) return app->windows[i];
    return NULL;
}

MacWindow *mac_front(const MacApp *app) {
    id shared = M0(id, CLASS("NSApplication"), "sharedApplication");
    MacWindow *w = mac_window_owner(M0(id, shared, "keyWindow"));
    if (!w) w = mac_window_owner(M0(id, shared, "mainWindow"));
    for (unsigned i = 0; !w && i < app->count; ++i) if (!app->windows[i]->closed) w = app->windows[i];
    return w;
}

static Vivid *front(void) {
    const MacWindow *w = current ? mac_front(current) : NULL;
    return w && !w->closed ? w->ui : NULL;
}

void mac_wake(void *data) {
    MacApp *app = data;
    CFRunLoopSourceSignal(app->source);
    CFRunLoopWakeUp(app->loop);
}

void mac_stop(MacApp *app) {
    if (app->stopped) return;
    app->stopped = true;
    id shared = M0(id, CLASS("NSApplication"), "sharedApplication");
    M1(void, shared, "stop:", id, nil);
    /* Stop takes effect after the next event, so send one. */
    id event =
        ((id (*)(id, SEL, Ulong, CGPoint, Ulong, double, long, id, short, long,
        long))objc_msgSend)(CLASS("NSEvent"),
        SEL("otherEventWithType:location:modifierFlags:timestamp:windowNumber:context:subtype:data1:data2:"),
        15, CGPointZero, 0, 0, 0, nil, 0, 0, 0);
    M2(void, shared, "postEvent:atStart:", id, BOOL, event, YES);
}

bool mac_quit(MacApp *app) {
    uint64_t at = 0;
    const uint64_t last = app->hub->opened;
    /* A handler may run a loop of its own, in which windows go away. */
    for (Vivid *ui; (ui = vv_window_after(app->hub, &at, last));) {
        const MacWindow *w = mac_find(app, ui);
        if (!w || w->closed) continue;
        ui->keep_open = false;
        vv_app_event(ui, (VividEvent){.kind = VV_QUIT});
        if (ui->keep_open) return false;
    }
    return true;
}

bool mac_window_ask(MacWindow *w) {
    if (w->closed) return true;
    if (!vv_close_window(w->ui)) return false;
    if (w->ui->app.stay_open) {
        M1(void, w->window, "orderOut:", id, nil);
        mac_window_state(w);
        return false;
    }
    w->closed = true;
    return true;
}

static void sweep(MacApp *app) {
    for (unsigned i = 0; i < app->count;) {
        MacWindow *w = app->windows[i];
        if (!w->closed || vv_busy(w->ui)) { ++i; continue; } /* Its handler may be running this loop. */
        memmove(app->windows + i, app->windows + i + 1, (--app->count - i) * sizeof(*app->windows));
        Vivid *ui = w->ui;
        mac_window_close(app, w);
        ui->shown = (VividWindowState){.hidden = true};
        if (ui != app->main) vivid_destroy(ui);
    }
}

static double interval(const MacWindow *w) {
    id screen = M0(id, w->window, "screen");
    const long rate = screen && M1(BOOL, screen, "respondsToSelector:", SEL, SEL("maximumFramesPerSecond")) ?
        M0(long, screen, "maximumFramesPerSecond") : 60;
    return 1.0 / (double)(rate > 0 ? rate : 60);
}

/* While a secret field has the keyboard, no other program can read what is typed. */
static void mac_secure(MacApp *app) {
    bool secret = false;
    for (unsigned i = 0; i < app->count; ++i) {
        const MacWindow *w = app->windows[i];
        VvTextTarget t;
        secret |= !w->closed && w->ui->shown.active && vv_text_target(w->ui, &t) && t.secret;
    }
    if (secret == app->secure) return;
    int (*set)(void) = 0;
    *(void **)&set = dlsym(RTLD_DEFAULT, secret ? "EnableSecureEventInput" : "DisableSecureEventInput");
    if (set && !set()) app->secure = secret; /* The system counts, so each call needs its counterpart. */
}

static void pump(MacApp *app) {
    if (app->pumping || app->stopped) return;
    app->pumping = true;
    id pool = vv_objc_pool();
    double next = INFINITY;
    if (app->quitting) {
        app->quitting = false;
        if (mac_quit(app)) mac_stop(app);
    }
    for (unsigned i = 0; i < app->count && !app->stopped; ++i) {
        MacWindow *w = app->windows[i];
        if (w->closed) continue;
        vivid_poll(w->ui, vv_now());
        if (w->closed) continue;
        const bool visible = mac_window_visible(w);
        if (!visible) mac_surface_shrink(w);
        if (visible && vv_now() < app->retry) next = fmin(next, app->retry);
        else if (visible && (app->limit || vivid_changed(w->ui))) {
            const double due = app->limit ? 0 : w->last + interval(w) * 0.95;
            if (vv_now() >= due) mac_window_render(w, false);
            if (app->limit && app->frames >= app->limit) mac_stop(app);
            if (app->limit) next = 0;
            else if (vivid_changed(w->ui)) next = fmin(next, w->last + interval(w));
        }
        next = fmin(next, vivid_deadline(w->ui));
    }
    sweep(app);
    mac_secure(app); /* A window that closes doesn't say that it lost the keyboard. */
    if (!app->count) mac_stop(app);
    const double wait = isfinite(next) ? fmax(0.0002, next - vv_now()) : 1e9;
    CFRunLoopTimerSetNextFireDate(app->timer, CFAbsoluteTimeGetCurrent() + wait);
    vv_objc_drain(pool);
    app->pumping = false;
}

static void on_source(void *data) { (void)data; }
static void on_timer(CFRunLoopTimerRef timer, void *data) { (void)timer; (void)data; }
static void on_idle(CFRunLoopObserverRef observer, CFRunLoopActivity activity, void *data) {
    (void)observer; (void)activity;
    pump(data);
}

static Ulong should_terminate(id self, SEL command, id sender) {
    (void)self; (void)command; (void)sender;
    if (current && mac_quit(current)) mac_stop(current);
    return 0;
}

static BOOL reopen(id self, SEL command, id sender, BOOL visible) {
    (void)self; (void)command; (void)sender;
    if (!current || visible) return YES;
    for (unsigned i = 0; i < current->count; ++i)
        if (!current->windows[i]->closed) {
            Vivid *ui = current->windows[i]->ui;
            mac_window_command(current, ui, VV_WINDOW_SHOW);
            vv_app_event(ui, (VividEvent){.kind = VV_REOPEN});
            break;
        }
    return NO;
}

static void open_urls(id self, SEL command, id sender, id urls) {
    (void)self; (void)command; (void)sender;
    Vivid *ui = front();
    char *lists[2] = {NULL, NULL};
    for (Ulong i = 0; ui && i < M0(Ulong, urls, "count"); ++i) {
        id url = M1(id, urls, "objectAtIndex:", Ulong, i);
        const bool file = M0(BOOL, url, "isFileURL");
        const char *text = file ? M0(const char *, url, "fileSystemRepresentation") :
            vv_objc_text(M0(id, url, "absoluteString"));
        mac_line(&lists[file], text);
    }
    for (unsigned i = 0; i < 2; ++i) {
        if (lists[i]) vv_app_event(ui, (VividEvent){.kind = i ? VV_FILES : VV_URL, .text = lists[i]});
        free(lists[i]);
    }
}

static id dock_menu(id self, SEL command, id sender) {
    (void)self; (void)command; (void)sender;
    if (current) mac_menu_update(current, current->dock_menu);
    return current ? current->dock_menu : nil;
}

static void menu_update(id self, SEL command, id menu) {
    (void)self; (void)command;
    if (current) mac_menu_update(current, menu);
}

static BOOL yes(id self, SEL command, id sender) { (void)self; (void)command; (void)sender; return YES; }
static BOOL no(id self, SEL command, id sender) { (void)self; (void)command; (void)sender; return NO; }

static void invoke(id self, SEL command, id item) {
    (void)self; (void)command;
    const MacWindow *w = current ? mac_front(current) : NULL;
    const unsigned action = (unsigned)M0(long, item, "tag");
    if (!w || w->closed) return;
    if (mac_offered(w, M0(id, M0(id, CLASS("NSApplication"), "sharedApplication"), "currentEvent")) &&
            vv_refused(w->ui, action)) return;
    vivid_invoke(w->ui, action);
}

static void tray(id self, SEL command, id item) {
    (void)self; (void)command; (void)item;
    Vivid *ui = front();
    if (ui) vivid_invoke(ui, current->tray_action);
}

static void quit(id self, SEL command, id item) {
    (void)self; (void)command; (void)item;
    if (current && mac_quit(current)) mac_stop(current);
}

static void quit_event(id self, SEL command, id event, id reply) {
    (void)self; (void)command; (void)event;
    if (!current || mac_quit(current)) { if (current) mac_stop(current); return; }
    id refused = M1(id, CLASS("NSAppleEventDescriptor"), "descriptorWithInt32:", int, -128);
    if (reply) M2(void, reply, "setParamDescriptor:forKeyword:", id, unsigned, refused, 0x6572726e);
}

static void motion(id self, SEL command, id note) {
    (void)self; (void)command; (void)note;
    if (!current) return;
    id workspace = M0(id, CLASS("NSWorkspace"), "sharedWorkspace");
    current->hub->reduced_motion = M0(BOOL, workspace, "accessibilityDisplayShouldReduceMotion");
    vv_dirty_all(current->hub);
}

static bool overlay(void) { return M0(long, CLASS("NSScroller"), "preferredScrollerStyle") == 1; }
static void scrollers(id self, SEL command, id note) {
    (void)self; (void)command; (void)note;
    if (!current) return;
    vv_scrollbars(current->hub, overlay());
    mac_wake(current);
}

static MacWindow *noted(id note) { return mac_window_owner(M0(id, note, "object")); }

static BOOL should_close(id self, SEL command, id window) {
    (void)self; (void)command;
    MacWindow *w = mac_window_owner(window);
    if (w) { mac_window_ask(w); mac_wake(w->app); }
    return NO;
}

static void changed(id self, SEL command, id note) {
    (void)self; (void)command;
    MacWindow *w = noted(note);
    if (w && w->ready) mac_window_state(w);
}

static void activity(id self, SEL command, id note) {
    (void)self;
    MacWindow *w = noted(note);
    if (!w || w->closed) return;
    const bool active = !strcmp(sel_getName(command), "windowDidBecomeKey:");
    vv_activate(w->ui, active);
    mac_secure(w->app);
}

static void turned(id self, SEL command, id note) {
    (void)self; (void)note;
    const bool active = !strcmp(sel_getName(command), "applicationDidBecomeActive:");
    if (!active) mac_show_cursor();
    for (unsigned i = 0; active && current && i < current->count; ++i) {
        const MacWindow *w = current->windows[i];
        if (!w->closed && !w->ui->shown.hidden && w->ui->pointer_inside && w->ui->cursor == VV_CURSOR_NONE)
            mac_set_cursor(VV_CURSOR_NONE);
    }
}

static void layout(id self, SEL command, id note) {
    (void)self; (void)command; (void)note;
    if (!current) return;
    mac_keyboard_changed(current);
    mac_wake(current);
}

static void seen(id self, SEL command, id note) {
    (void)self; (void)command;
    MacWindow *w = noted(note);
    if (w && !w->closed) mac_wake(w->app);
}

static id delegate(void) {
    Class c = objc_getClass("VividDelegate");
    if (!c) {
        c = objc_allocateClassPair(objc_getClass("NSObject"), "VividDelegate", 0);
        if (!c) return nil;
        const struct { const char *name; void (*run)(void); const char *types; } methods[] = {
            {"applicationShouldTerminate:", (void (*)(void))should_terminate, "Q@:@"},
            {"applicationShouldTerminateAfterLastWindowClosed:", (void (*)(void))no, "c@:@"},
            {"applicationSupportsSecureRestorableState:", (void (*)(void))yes, "c@:@"},
            {"applicationShouldHandleReopen:hasVisibleWindows:", (void (*)(void))reopen, "c@:@c"},
            {"application:openURLs:", (void (*)(void))open_urls, "v@:@@"},
            {"applicationDidBecomeActive:", (void (*)(void))turned, "v@:@"},
            {"applicationDidResignActive:", (void (*)(void))turned, "v@:@"},
            {"applicationDockMenu:", (void (*)(void))dock_menu, "@@:@"},
            {"vividinvoke:", (void (*)(void))invoke, "v@:@"},
            {"vividtray:", (void (*)(void))tray, "v@:@"},
            {"vividquit:", (void (*)(void))quit, "v@:@"},
            {"vividquit:reply:", (void (*)(void))quit_event, "v@:@@"},
            {"vividmotion:", (void (*)(void))motion, "v@:@"},
            {"vividscrollers:", (void (*)(void))scrollers, "v@:@"},
            {"vividlayout:", (void (*)(void))layout, "v@:@"},
            {"menuNeedsUpdate:", (void (*)(void))menu_update, "v@:@"},
            {"windowShouldClose:", (void (*)(void))should_close, "c@:@"},
            {"windowDidMove:", (void (*)(void))changed, "v@:@"},
            {"windowDidResize:", (void (*)(void))changed, "v@:@"},
            {"windowDidMiniaturize:", (void (*)(void))changed, "v@:@"},
            {"windowDidDeminiaturize:", (void (*)(void))changed, "v@:@"},
            {"windowDidEnterFullScreen:", (void (*)(void))changed, "v@:@"},
            {"windowDidExitFullScreen:", (void (*)(void))changed, "v@:@"},
            {"windowDidBecomeKey:", (void (*)(void))activity, "v@:@"},
            {"windowDidResignKey:", (void (*)(void))activity, "v@:@"},
            {"windowDidChangeOcclusionState:", (void (*)(void))seen, "v@:@"},
        };
        for (size_t i = 0; i < sizeof(methods) / sizeof(*methods); ++i)
            class_addMethod(c, SEL(methods[i].name), (IMP)methods[i].run, methods[i].types);
        objc_registerClassPair(c);
    }
    return M0(id, M0(id, (id)c, "alloc"), "init");
}

static Vivid *window_open(void *data, Vivid *parent, const VividApp *app, void *state) {
    MacApp *mac = data;
    if (mac->stopped) return NULL;
    Vivid *ui = vv_window(mac->hub, app, state);
    if (!ui) return NULL;
    if (mac_window_open(mac, ui, mac_find(mac, parent))) return ui;
    vivid_destroy(ui);
    return NULL;
}

static void cursor(void *data, Vivid *ui, VividCursor shape) { (void)data; (void)ui; mac_set_cursor(shape); }

static void input_moved(void *data, Vivid *ui, bool active, VividRect caret) {
    (void)active; (void)caret;
    MacWindow *w = mac_find(data, ui);
    mac_secure(data);
    VvTextTarget t;
    if (!w || w->closed) return;
    if (!vv_text_target(ui, &t) || !t.marking) { mac_settle(w); return; }
    M0(void, M0(id, CLASS("NSTextInputContext"), "currentInputContext"), "invalidateCharacterCoordinates");
}

static bool native(void *data, const Vivid *ui, VividNative *out) {
    const MacWindow *w = mac_find(data, ui);
    if (!w || w->closed) return false;
    *out = (VividNative){.kind = VV_NATIVE_MAC, .window = w->window, .view = w->view};
    return true;
}

static bool gpu(void *data, VividGpu *out) {
    const MacApp *app = data;
    const char *name = app->metal.device ? vv_objc_text(M0(id, app->metal.device, "name")) : NULL;
    if (!name) return false;
    snprintf(out->name, sizeof(out->name), "%s", name);
    snprintf(out->driver, sizeof(out->driver), "Metal");
    return true;
}

static void close_app(void *data) {
    MacApp *app = data;
    CFRelease(app->source);
    free(app->windows);
    free(app);
}

static const VvHost host = {
    .close = close_app, .wake = mac_wake, .clipboard_set = mac_clipboard_set,
    .clipboard_set_secret = mac_clipboard_set_secret, .clipboard = mac_clipboard,
    .clipboard_set_image = mac_clipboard_set_image, .clipboard_image = mac_clipboard_image, .open = mac_open,
    .pick = mac_pick, .prompt = mac_prompt, .menus = mac_menus, .dock_menu = mac_dock_menu,
    .recent = mac_recent, .tray = mac_tray, .dock = mac_dock, .secret_set = mac_secret_set,
    .secret = mac_secret, .secret_delete = mac_secret_delete, .window_open = window_open,
    .window = mac_window_command, .window_frame = mac_window_frame, .title = mac_window_title,
    .edited = mac_window_edited, .displays = mac_displays, .cursor = cursor, .input_moved = input_moved,
    .app_path = mac_app_path, .window_backdrop = mac_window_backdrop, .window_native = native,
    .window_display = mac_window_display, .window_tabs = mac_window_tabs,
    .window_tab_group = mac_window_tab_group, .windows = mac_windows,
    .clipboard_set_with = mac_clipboard_set_with, .clipboard_metadata = mac_clipboard_metadata,
    .clipboard_files = mac_clipboard_files, .clipboard_set_picture = mac_clipboard_set_picture,
    .clipboard_picture = mac_clipboard_picture, .url_scheme = mac_url_scheme, .helper = mac_helper,
    .gpu = gpu, .web = &mac_web, .capture = &mac_capture, .keyboard = mac_keyboard, .key_at = mac_key_at,
};

/* Compiling the shader and starting AppKit both take a while, and neither needs the other. */
typedef struct { MacMetal metal; VvThread thread; bool threaded, ok; } Early;

static VV_THREAD prepare(void *data) {
    Early *e = data;
    id pool = vv_objc_pool();
    e->ok = mac_metal_open(&e->metal);
    vv_objc_drain(pool);
    return VV_THREAD_END;
}

static bool begin(MacApp *app) {
    CFRunLoopSourceContext source = {.info = app, .perform = on_source};
    CFRunLoopObserverContext observer = {.info = app};
    app->loop = CFRunLoopGetMain();
    app->source = CFRunLoopSourceCreate(NULL, 0, &source);
    app->observer = CFRunLoopObserverCreate(NULL, kCFRunLoopBeforeWaiting, true, 0, on_idle, &observer);
    app->timer = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent() + 1e9, 1e9, 0, 0, on_timer, NULL);
    if (!app->source || !app->observer || !app->timer) return false;
    CFRunLoopAddSource(app->loop, app->source, kCFRunLoopCommonModes);
    CFRunLoopAddObserver(app->loop, app->observer, kCFRunLoopCommonModes);
    CFRunLoopAddTimer(app->loop, app->timer, kCFRunLoopCommonModes);
    mac_releases(app, true);
    return mac_view_register() && mac_window_register() && (app->delegate = delegate());
}

static void finish(MacApp *app) {
    mac_releases(app, false);
    if (app->observer) { CFRunLoopObserverInvalidate(app->observer); CFRelease(app->observer); }
    if (app->timer) { CFRunLoopTimerInvalidate(app->timer); CFRelease(app->timer); }
    for (unsigned i = 0; i < app->count; ++i) app->windows[i]->closed = true;
    sweep(app);
    mac_secure(app);
    mac_metal_close(app);
    mac_tray_close(app);
    vv_objc_release(app->dock_menu);
    id shared = M0(id, CLASS("NSApplication"), "sharedApplication");
    id center = M0(id, M0(id, CLASS("NSWorkspace"), "sharedWorkspace"), "notificationCenter");
    M1(void, center, "removeObserver:", id, app->delegate);
    M1(void, M0(id, CLASS("NSNotificationCenter"), "defaultCenter"), "removeObserver:", id, app->delegate);
    M1(void, shared, "setDelegate:", id, nil);
    vv_objc_release(app->delegate);
    if (app->source) CFRunLoopSourceInvalidate(app->source);
}

static bool agent(void) {
    id value = M1(id, M0(id, CLASS("NSBundle"), "mainBundle"), "objectForInfoDictionaryKey:", id,
        vv_objc_string("LSUIElement"));
    return value && M0(BOOL, value, "boolValue");
}

int vv_native(Vivid *ui, unsigned limit) {
    MacApp *app = calloc(1, sizeof(*app));
    if (!app) return 1;
    id pool = vv_objc_pool();
    *app = (MacApp){.hub = ui->hub, .main = ui, .limit = limit};
    Early early = {0};
    early.threaded = vv_thread(&early.thread, prepare, &early);
    id shared = M0(id, CLASS("NSApplication"), "sharedApplication");
    if (!agent()) M1(BOOL, shared, "setActivationPolicy:", long, 0);
    bool ok = begin(app);
    if (app->source) vv_adopt(ui->hub, &host, app);
    current = app;
    if (ok) {
        ui->hub->keep_pixels = false;
        M1(void, shared, "setDelegate:", id, app->delegate);
        id events = M0(id, CLASS("NSAppleEventManager"), "sharedAppleEventManager");
        M4(void, events, "setEventHandler:andSelector:forEventClass:andEventID:", id, SEL, unsigned, unsigned,
           app->delegate, SEL("vividquit:reply:"), 0x61657674, 0x71756974);
        id workspace = M0(id, CLASS("NSWorkspace"), "sharedWorkspace");
        M4(void, M0(id, workspace, "notificationCenter"), "addObserver:selector:name:object:", id, SEL, id,
            id, app->delegate, SEL("vividmotion:"),
            vv_objc_string("NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification"), nil);
        M4(void, M0(id, CLASS("NSNotificationCenter"), "defaultCenter"), "addObserver:selector:name:object:",
            id, SEL, id, id, app->delegate, SEL("vividscrollers:"),
            vv_objc_string("NSPreferredScrollerStyleDidChangeNotification"), nil);
        M4(void, M0(id, CLASS("NSNotificationCenter"), "defaultCenter"), "addObserver:selector:name:object:",
            id, SEL, id, id, app->delegate, SEL("vividlayout:"),
            vv_objc_string("NSTextInputContextKeyboardSelectionDidChangeNotification"), nil);
        ui->hub->scrollbars_hide = overlay();
        const char *look = vv_objc_text(M0(id, M0(id, shared, "effectiveAppearance"), "name"));
        ui->hub->dark = look && strstr(look, "Dark");
        ui->hub->reduced_motion = M0(BOOL, workspace, "accessibilityDisplayShouldReduceMotion");
        if (!app->menu) mac_menu_default(app, ui->app.title);
        M0(void, shared, "finishLaunching");
    }
    if (early.threaded) vv_join(early.thread);
    else prepare(&early);
    app->metal = early.metal;
    if (ok && early.ok) {
        ok = mac_window_open(app, ui, NULL) != NULL;
        if (!ok) fputs("Cannot open a window\n", stderr);
        mac_keyboard_changed(app);
    } else ok = false;
    if (ok && !app->result) {
        if (!ui->app.unfocused && !ui->app.hidden) M1(void, shared, "activateIgnoringOtherApps:", BOOL, YES);
        if (!app->stopped) M0(void, shared, "run");
    }
    finish(app);
    current = NULL;
    vv_objc_drain(pool);
    const int result = ok ? app->result : 1;
    const unsigned frames = app->frames;
    if (!app->source) free(app);
    if (limit && !result) {
        if (vivid_stats(ui).overflow || frames < limit) return 1;
        fprintf(stderr, "%s submitted %u frames\n", vivid_backend(), frames);
    }
    return result;
}
#else
typedef int vivid_app_unused;
#endif
