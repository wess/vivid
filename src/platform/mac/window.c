#if defined(__APPLE__)
#include "host.h"

enum { TITLED = 1, CLOSABLE = 2, MINIATURIZABLE = 4, RESIZABLE = 8, PANEL = 1 << 7, FULL_CONTENT = 1 << 15,
    FULLSCREEN = 1 << 14 };
enum { ALL_SPACES = 1, OVER_FULLSCREEN = 1 << 8 };

static double mac_height(void) {
    id screens = M0(id, CLASS("NSScreen"), "screens");
    if (!screens || !M0(Ulong, screens, "count")) return 0;
    return vv_objc_rect(M1(id, screens, "objectAtIndex:", Ulong, 0), "frame").size.height;
}

VividRect mac_flipped(CGRect r) {
    return (VividRect){(float)r.origin.x, (float)(mac_height() - r.origin.y - r.size.height),
                       (float)r.size.width, (float)r.size.height};
}

static CGRect unflipped(VividRect r) { return CGRectMake(r.x, mac_height() - r.y - r.h, r.w, r.h); }

static BOOL yes(id self, SEL command) { (void)self; (void)command; return YES; }

MacWindow *mac_window_owner(id window) {
    void *w = NULL;
    if (window) object_getInstanceVariable(window, "vivid", &w);
    return w;
}

bool mac_window_register(void) {
    if (objc_getClass("VividWindow")) return true;
    static const char *const bases[] = {"NSWindow", "NSPanel"},
        *const names[] = {"VividWindow", "VividPanel"};
    bool ok = true;
    for (unsigned i = 0; i < 2; ++i) {
        Class c = objc_allocateClassPair(objc_getClass(bases[i]), names[i], 0);
        if (!c) return false;
        ok &= class_addIvar(c, "vivid", sizeof(void *), 3, "^v");
        ok &= class_addMethod(c, SEL("canBecomeKeyWindow"), (IMP)(void (*)(void))yes, "c@:");
        if (!i) ok &= class_addMethod(c, SEL("canBecomeMainWindow"), (IMP)(void (*)(void))yes, "c@:");
        objc_registerClassPair(c);
    }
    return ok;
}

static void buttons(MacWindow *w) {
    const VividPoint at = w->ui->app.buttons;
    if (w->ui->app.frame != VV_FRAME_HIDDEN || (at.x <= 0 && at.y <= 0) || w->ui->shown.fullscreen) return;
    float x = at.x;
    for (long i = 0; i < 3; ++i) {
        id button = M1(id, w->window, "standardWindowButton:", long, i);
        if (!button) continue;
        const CGRect frame = vv_objc_rect(button, "frame"),
            bar = vv_objc_rect(M0(id, button, "superview"), "frame");
        M1(void, button, "setFrameOrigin:", CGPoint,
            CGPointMake(x, bar.size.height - at.y - frame.size.height));
        x += (float)frame.size.width + 6;
    }
}

void mac_window_state(MacWindow *w) {
    if (w->closed) return;
    VividWindowState *s = &w->ui->shown;
    s->frame = mac_flipped(vv_objc_rect(w->window, "frame"));
    s->hidden = !M0(BOOL, w->window, "isVisible");
    s->minimized = M0(BOOL, w->window, "isMiniaturized");
    s->fullscreen = (M0(Ulong, w->window, "styleMask") & FULLSCREEN) != 0;
    s->maximized = !s->fullscreen && (M0(Ulong, w->window, "styleMask") & RESIZABLE) &&
        M0(BOOL, w->window, "isZoomed");
    if (w->restore && w->ready && !s->fullscreen && !s->minimized) *w->restore = s->frame;
    if ((s->hidden || s->minimized) && w->ui->cursor == VV_CURSOR_NONE) mac_show_cursor();
    buttons(w);
}

bool mac_window_visible(const MacWindow *w) {
    return !w->closed && M0(BOOL, w->window, "isVisible") && !M0(BOOL, w->window, "isMiniaturized") &&
           (!w->drawn || (M0(Ulong, w->window, "occlusionState") & 2));
}

bool mac_window_render(MacWindow *w, bool resizing) {
    if (w->closed) return true;
    if (w->drawing || vv_busy(w->ui)) { w->ui->dirty = true; return true; }
    const CGRect r = vv_objc_rect(w->view, "bounds");
    const float scale = (float)M0(CGFloat, w->window, "backingScaleFactor");
    if (r.size.width < 1 || r.size.height < 1 || scale <= 0) return true;
    id pool = vv_objc_pool();
    w->drawing = true;
    M1(void, w->surface.layer, "setContentsScale:", CGFloat, scale);
    M1(void, w->surface.layer, "setDrawableSize:", CGSize,
       CGSizeMake(round(r.size.width * scale), round(r.size.height * scale)));
    const bool built = vivid_frame(w->ui, (float)r.size.width, (float)r.size.height, scale, vv_now());
    const int drew = built ? mac_metal_draw(w->app, w, resizing) : 0;
    w->drawing = false;
    vv_objc_drain(pool);
    if (!built) { w->app->retry = vv_now() + 0.5; return true; }
    if (drew < 0) return mac_metal_recover(w->app);
    w->last = vv_now();
    w->shrunk = false;
    if (!drew) { w->ui->dirty = true; return true; }
    w->app->frames++;
    w->app->losses = 0;
    if (!w->drawn++) vv_ready(w->ui);
    return true;
}

static Ulong style(const VividApp *a) {
    Ulong mask = a->frame == VV_FRAME_NONE || a->kind == VV_WINDOW_POPUP ? 0 : TITLED | CLOSABLE;
    if (!a->no_minimize && a->kind != VV_WINDOW_POPUP) mask |= MINIATURIZABLE;
    if (!a->fixed_size && a->kind != VV_WINDOW_POPUP) mask |= RESIZABLE;
    if (a->frame == VV_FRAME_HIDDEN) mask |= FULL_CONTENT;
    if (a->kind == VV_WINDOW_POPUP) mask |= PANEL;
    return mask;
}

static bool on_screen(CGRect frame) {
    id screens = M0(id, CLASS("NSScreen"), "screens");
    for (Ulong i = 0; i < M0(Ulong, screens, "count"); ++i) {
        const CGRect seen = CGRectIntersection(frame,
            vv_objc_rect(M1(id, screens, "objectAtIndex:", Ulong, i), "visibleFrame"));
        if (!CGRectIsNull(seen) && seen.size.width > 80 && seen.size.height > 40) return true;
    }
    return false;
}

static void position(id window, const VividApp *a, const MacWindow *parent) {
    const VividRect *saved = a->restore;
    if (saved && saved->w >= 1 && saved->h >= 1 && on_screen(unflipped(*saved))) {
        M2(void, window, "setFrame:display:", CGRect, BOOL, unflipped(*saved), NO);
        return;
    }
    if (mac_display_center(window, a->display)) return;
    if (!parent || parent->closed) { M0(void, window, "center"); return; }
    const CGRect at = vv_objc_rect(parent->window, "frame"), own = vv_objc_rect(window, "frame");
    M1(void, window, "setFrameOrigin:", CGPoint, CGPointMake(at.origin.x + 28,
       at.origin.y + at.size.height - own.size.height - 28));
}

static void shape(MacWindow *w, const MacWindow *parent) {
    const VividApp *a = &w->ui->app;
    id window = w->window;
    position(window, a, parent);
    if (a->kind == VV_WINDOW_POPUP) {
        M1(void, window, "setLevel:", long, 101);
        M1(void, window, "setHasShadow:", BOOL, YES);
        M1(void, window, "setCollectionBehavior:", Ulong, ALL_SPACES | OVER_FULLSCREEN);
    }
    if (a->kind == VV_WINDOW_FLOATING) M1(void, window, "setLevel:", long, 3);
    if (a->frame == VV_FRAME_HIDDEN) {
        M1(void, window, "setTitlebarAppearsTransparent:", BOOL, YES);
        M1(void, window, "setTitleVisibility:", long, 1);
    }
    if (a->no_move) M1(void, window, "setMovable:", BOOL, NO);
    mac_backdrop(w);
    mac_tab_group(w, a->tab_group);
    const CGSize least = CGSizeMake(a->min_width ? a->min_width : a->kind ? 1 : 480,
                                    a->min_height ? a->min_height : a->kind ? 1 : 360);
    M1(void, window, "setContentMinSize:", CGSize, least);
    if (a->max_width || a->max_height)
        M1(void, window, "setContentMaxSize:", CGSize, CGSizeMake(a->max_width ? a->max_width : 1e5,
                                                                  a->max_height ? a->max_height : 1e5));
}

MacWindow *mac_window_open(MacApp *app, Vivid *ui, MacWindow *parent) {
    MacWindow *w = calloc(1, sizeof(*w));
    if (!w || !vv_reserve((void **)&app->windows, &app->capacity, (size_t)app->count + 1,
            sizeof(*app->windows), 256)) {
        free(w);
        return NULL;
    }
    *w = (MacWindow){.app = app, .ui = ui, .restore = ui->app.restore};
    ui->window = w;
    const VividApp *a = &ui->app;
    const bool panel = a->kind == VV_WINDOW_POPUP;
    const CGRect frame = CGRectMake(0, 0, a->width ? a->width : 1024, a->height ? a->height : 720);
    w->window = M0(id, CLASS(panel ? "VividPanel" : "VividWindow"), "alloc");
    object_setInstanceVariable(w->window, "vivid", w);
    w->window = M4(id, w->window, "initWithContentRect:styleMask:backing:defer:", CGRect, Ulong, Ulong, BOOL,
                   frame, style(a), 2, NO);
    if (!w->window || !mac_surface_open(&app->metal, &w->surface, a->backdrop == VV_BACKDROP_OPAQUE) ||
        !(w->view = mac_view_create(w, frame))) {
        mac_surface_close(&w->surface);
        vv_objc_release(w->window);
        free(w);
        ui->window = NULL;
        return NULL;
    }
    app->windows[app->count++] = w;
    M1(void, w->window, "setReleasedWhenClosed:", BOOL, NO);
    M1(void, w->window, "setTitle:", id, vv_objc_string(a->title ? a->title : "Vivid"));
    M1(void, w->window, "setAcceptsMouseMovedEvents:", BOOL, YES);
    M1(void, w->window, "setContentView:", id, w->view);
    shape(w, parent);
    M1(void, w->window, "setDelegate:", id, app->delegate);
    M1(void, w->window, "makeFirstResponder:", id, w->view);
    w->ready = true;
    if (!a->hidden) {
        /* The first frame is ready before the window shows, so it never flashes. */
        mac_window_render(w, false);
        if (a->unfocused || panel) M0(void, w->window, "orderFrontRegardless");
        else M1(void, w->window, "makeKeyAndOrderFront:", id, nil);
        if (a->maximized && !M0(BOOL, w->window, "isZoomed")) M1(void, w->window, "zoom:", id, nil);
        if (a->fullscreen) M1(void, w->window, "toggleFullScreen:", id, nil);
    }
    mac_window_state(w);
    return w;
}

void mac_window_close(MacApp *app, MacWindow *w) {
    vv_webs_close(w->ui);
    if (w->ui->cursor == VV_CURSOR_NONE) mac_show_cursor();
    if (w->surface.layer && !mac_surface_close(&w->surface)) app->result = 1;
    M1(void, w->window, "setDelegate:", id, nil);
    object_setInstanceVariable(w->view, "vivid", NULL);
    object_setInstanceVariable(w->window, "vivid", NULL);
    if (w->tracking) {
        M1(void, w->view, "removeTrackingArea:", id, w->tracking);
        vv_objc_release(w->tracking);
    }
    M0(void, w->window, "close");
    vv_objc_release(w->view);
    vv_objc_release(w->window);
    w->ui->window = NULL;
    free(w);
}

void mac_window_twice(MacWindow *w) {
    id defaults = M0(id, CLASS("NSUserDefaults"), "standardUserDefaults");
    const char *action = vv_objc_text(M1(id, defaults, "stringForKey:", id,
        vv_objc_string("AppleActionOnDoubleClick")));
    if (action && !strcmp(action, "None")) return;
    mac_window_command(w->app, w->ui, action && !strcmp(action, "Minimize") ? VV_WINDOW_MINIMIZE :
        VV_WINDOW_ZOOM);
}

bool mac_window_command(void *data, Vivid *ui, VividCommand command) {
    MacApp *app = data;
    MacWindow *w = mac_find(app, ui);
    id shared = M0(id, CLASS("NSApplication"), "sharedApplication");
    switch (command) {
        case VV_APP_HIDE: M1(void, shared, "hide:", id, nil); return true;
        case VV_APP_HIDE_OTHERS: M1(void, shared, "hideOtherApplications:", id, nil); return true;
        case VV_APP_SHOW_ALL: M1(void, shared, "unhideAllApplications:", id, nil); return true;
        case VV_APP_QUIT: app->quitting = true; mac_wake(app); return true;
        case VV_WINDOW_CHARACTERS: M1(void, shared, "orderFrontCharacterPalette:", id, nil); return true;
        default: break;
    }
    if (!w || w->closed) return false;
    switch (command) {
        case VV_WINDOW_CLOSE: mac_window_ask(w); mac_wake(app); return true;
        case VV_WINDOW_HIDE: M1(void, w->window, "orderOut:", id, nil); break;
        case VV_WINDOW_SHOW: case VV_WINDOW_RAISE:
            if (M0(BOOL, w->window, "isMiniaturized")) M1(void, w->window, "deminiaturize:", id, nil);
            M1(void, w->window, "makeKeyAndOrderFront:", id, nil);
            M1(void, shared, "activateIgnoringOtherApps:", BOOL, YES);
            ui->dirty = true;
            break;
        case VV_WINDOW_MINIMIZE: M1(void, w->window, "miniaturize:", id, nil); break;
        case VV_WINDOW_ZOOM: /* The window can't draw the steps until the handler returns. */
            M3(void, w->window, "performSelector:withObject:afterDelay:", SEL, id, double,
                SEL("zoom:"), nil, 0.0);
            break;
        case VV_WINDOW_FULLSCREEN: M1(void, w->window, "toggleFullScreen:", id, nil); break;
        case VV_WINDOW_DRAG: {
            id event = M0(id, shared, "currentEvent");
            if (event) M1(void, w->window, "performWindowDragWithEvent:", id, event);
            return event != nil;
        }
        case VV_WINDOW_MERGE_TABS: M1(void, w->window, "mergeAllWindows:", id, nil); break;
        case VV_WINDOW_MOVE_TAB: M1(void, w->window, "moveTabToNewWindow:", id, nil); break;
        case VV_WINDOW_NEXT_TAB: case VV_WINDOW_PREVIOUS_TAB: case VV_WINDOW_SELECT_TAB:
            if (!mac_tab_select(w, command)) return false;
            break;
        case VV_WINDOW_TAB_BAR: M1(void, w->window, "toggleTabBar:", id, nil); break;
        case VV_WINDOW_TAB_OVERVIEW: M1(void, w->window, "toggleTabOverview:", id, nil); break;
        default: return false;
    }
    mac_window_state(w);
    mac_wake(app);
    return true;
}

bool mac_window_frame(void *data, Vivid *ui, const VividRect *frame, bool move, bool resize) {
    MacWindow *w = mac_find(data, ui);
    if (!w || w->closed) return false;
    if (resize) {
        const CGRect before = vv_objc_rect(w->window, "frame");
        M1(void, w->window, "setContentSize:", CGSize, CGSizeMake(frame->w, frame->h));
        const CGRect after = vv_objc_rect(w->window, "frame");
        M1(void, w->window, "setFrameOrigin:", CGPoint,
           CGPointMake(before.origin.x, before.origin.y + before.size.height - after.size.height));
    }
    if (move)
        M1(void, w->window, "setFrameTopLeftPoint:", CGPoint, CGPointMake(frame->x, mac_height() - frame->y));
    mac_window_state(w);
    return true;
}

bool mac_window_title(void *data, Vivid *ui, const char *title) {
    MacWindow *w = mac_find(data, ui);
    if (w && !w->closed) M1(void, w->window, "setTitle:", id, vv_objc_string(title));
    return w != NULL;
}

bool mac_window_edited(void *data, Vivid *ui, bool edited) {
    MacWindow *w = mac_find(data, ui);
    if (w && !w->closed) M1(void, w->window, "setDocumentEdited:", BOOL, edited);
    return w != NULL;
}
#else
typedef int vivid_window_mac_unused;
#endif
