#if defined(__APPLE__)
#include "host.h"

MacWindow *mac_view_window(id view) {
    void *window = NULL;
    object_getInstanceVariable(view, "vivid", &window);
    return window;
}

Vivid *mac_view_ui(id view) {
    MacWindow *w = mac_view_window(view);
    return w && !w->closed ? w->ui : NULL;
}

static Vivid *live(id self) { return mac_view_ui(self); }

static CGPoint place(id self, id event) {
    return M2(CGPoint, self, "convertPoint:fromView:", CGPoint, id,
        M0(CGPoint, event, "locationInWindow"), nil);
}

static BOOL yes(id self, SEL command) { (void)self; (void)command; return YES; }
static BOOL no(id self, SEL command) { (void)self; (void)command; return NO; }

static BOOL first_mouse(id self, SEL command, id event) {
    (void)command;
    MacWindow *w = mac_view_window(self);
    if (w) w->first_at = event ? M0(double, event, "timestamp") : 0;
    return YES;
}

static id layer(id self, SEL command) {
    (void)command;
    MacWindow *w = mac_view_window(self);
    return w ? w->surface.layer : nil;
}

static void send(id self, id event, VividEventKind kind, int button) {
    MacWindow *w = mac_view_window(self);
    Vivid *ui = live(self);
    if (!ui) return;
    const CGPoint p = place(self, event);
    const unsigned mods = mac_modifiers(M0(Ulong, event, "modifierFlags"));
    if (button == VV_PRIMARY) {
        if (kind == VV_POINTER_DOWN) w->held_secondary = (mods & VV_CONTROL) != 0;
        if (w->held_secondary) button = VV_SECONDARY;
    }
    if (kind == VV_POINTER_DOWN && button == VV_PRIMARY &&
            vv_area(ui, (float)p.x, (float)p.y) == VV_AREA_DRAG) {
        if (M0(long, event, "clickCount") == 2) mac_window_twice(w);
        else if (!ui->app.no_move) M1(void, w->window, "performWindowDragWithEvent:", id, event);
        return;
    }
    const bool press = kind != VV_POINTER_MOVE;
    vivid_mouse(ui, (VividPointer){.kind = kind, .x = (float)p.x, .y = (float)p.y,
        .button = (VividButton)button, .modifiers = mods,
        .clicks = press ? (int)M0(long, event, "clickCount") : 0, .first = kind == VV_POINTER_DOWN &&
        w->first_at > 0 && w->first_at == M0(double, event, "timestamp")});
}

static int other(id event) {
    const long n = M0(long, event, "buttonNumber");
    return n == 2 ? VV_MIDDLE : n == 3 ? VV_BACK : n == 4 ? VV_FORWARD : 0;
}

static void down(id self, SEL c, id e) { (void)c; send(self, e, VV_POINTER_DOWN, VV_PRIMARY); }
static void up(id self, SEL c, id e) { (void)c; send(self, e, VV_POINTER_UP, VV_PRIMARY); }
static void right_down(id self, SEL c, id e) { (void)c; send(self, e, VV_POINTER_DOWN, VV_SECONDARY); }
static void right_up(id self, SEL c, id e) { (void)c; send(self, e, VV_POINTER_UP, VV_SECONDARY); }

static void other_down(id self, SEL c, id e) {
    (void)c;
    if (other(e)) send(self, e, VV_POINTER_DOWN, other(e));
}

static void other_up(id self, SEL c, id e) { (void)c; if (other(e)) send(self, e, VV_POINTER_UP, other(e)); }
static void moved(id self, SEL c, id e) { (void)c; send(self, e, VV_POINTER_MOVE, 0); }

static void swipe(id self, SEL command, id event) {
    (void)command;
    enum { ENDED = 8 };
    const CGFloat way = M0(CGFloat, event, "deltaX");
    if (M0(Ulong, event, "phase") != ENDED || way == 0) return;
    const CGPoint p = place(self, event);
    for (int kind = 0; kind < 2 && live(self); ++kind)
        vivid_mouse(live(self), (VividPointer){.kind = kind ? VV_POINTER_UP : VV_POINTER_DOWN,
            .x = (float)p.x, .y = (float)p.y, .button = way > 0 ? VV_BACK : VV_FORWARD,
            .modifiers = mac_modifiers(M0(Ulong, event, "modifierFlags")), .clicks = 1});
}

static void left(id self, SEL command, id event) {
    (void)command; (void)event;
    Vivid *ui = live(self);
    if (ui && !ui->primary_down) vivid_leave(ui);
}

static VividPhase phase(id event) {
    enum { BEGAN = 1, CHANGED = 4, ENDED = 8, CANCELLED = 16, RESTING = 32 };
    const Ulong coasting = M0(Ulong, event, "momentumPhase"), touch = M0(Ulong, event, "phase");
    if (coasting) return coasting & (ENDED | CANCELLED) ? VV_PHASE_ENDED : VV_PHASE_COASTING;
    return touch & (BEGAN | RESTING) ? VV_PHASE_BEGAN : touch & (ENDED | CANCELLED) ? VV_PHASE_ENDED :
        touch ? VV_PHASE_MOVED : VV_PHASE_NONE;
}

static void wheel(id self, SEL command, id event) {
    (void)command;
    Vivid *ui = live(self);
    if (!ui) return;
    const CGPoint p = place(self, event);
    const bool precise = M0(BOOL, event, "hasPreciseScrollingDeltas");
    const double unit = precise ? 1 : 16;
    const double dx = M0(CGFloat, event, "scrollingDeltaX") * unit,
        dy = M0(CGFloat, event, "scrollingDeltaY") * unit;
    vivid_scroll_with(ui, (VividWheel){.x = (float)p.x, .y = (float)p.y, .dx = (float)-dx, .dy = (float)-dy,
        .precise = precise, .phase = phase(event),
        .modifiers = mac_modifiers(M0(Ulong, event, "modifierFlags")) & ~(unsigned)VV_SHIFT});
}

/* Command shortcuts arrive here before the menus see them. */
static BOOL equivalent(id self, SEL command, id event) {
    (void)command;
    MacWindow *w = mac_view_window(self);
    Vivid *ui = live(self);
    const unsigned mods = mac_modifiers(M0(Ulong, event, "modifierFlags"));
    if (!ui || M0(Ulong, event, "type") != 10 || !(mods & (VV_SUPER | VV_CONTROL))) return NO;
    if (w->marked && !(mods & VV_SUPER)) return NO;
    if (M0(id, w->window, "firstResponder") != self) return NO;
    w->tried = true;
    w->tried_at = M0(double, event, "timestamp");
    return vivid_keystroke(ui, mac_stroke(w->app, event));
}

static void key_down(id self, SEL command, id event) {
    (void)command;
    MacWindow *w = mac_view_window(self);
    Vivid *ui = live(self);
    if (!ui) return;
    const unsigned mods = mac_modifiers(M0(Ulong, event, "modifierFlags"));
    VvTextTarget t;
    const bool writes = vv_text_target(ui, &t), composing = t.marking;
    const bool again = w->tried && w->tried_at == M0(double, event, "timestamp");
    w->tried = false;
    if (!composing && !again && vivid_keystroke(ui, mac_stroke(w->app, event))) {
        M1(void, CLASS("NSCursor"), "setHiddenUntilMouseMoves:", BOOL, writes);
        return;
    }
    if (mods & VV_SUPER || (mods & VV_CONTROL && !composing)) return;
    w->command = false;
    M1(void, self, "interpretKeyEvents:", id, M1(id, CLASS("NSArray"), "arrayWithObject:", id, event));
    /* The key ended the composition and still has its own meaning, such as Return after Telex. */
    if (composing && w->command && (ui = live(self))) vivid_keystroke(ui, mac_stroke(w->app, event));
}

bool mac_offered(const MacWindow *w, id event) {
    return event && M0(Ulong, event, "type") == 10 && w->tried_at == M0(double, event, "timestamp");
}

static void key_up(id self, SEL command, id event) {
    (void)command;
    Vivid *ui = live(self);
    if (!ui) return;
    const VividKeystroke k = mac_stroke(mac_view_window(self)->app, event);
    const VividKeyboardKey key = vv_typed(&k).key;
    if (key) vivid_key_up(ui, key, mac_modifiers(M0(Ulong, event, "modifierFlags")));
}

static void flags(id self, SEL command, id event) {
    (void)command;
    Vivid *ui = live(self);
    if (ui) vivid_modifiers(ui, mac_modifiers(M0(Ulong, event, "modifierFlags")));
}

static void edit(id self, SEL command, id sender) {
    (void)sender;
    Vivid *ui = live(self);
    const char *name = sel_getName(command);
    const VividKeyboardKey key = !strcmp(name, "cut:") ? 'x' : !strcmp(name, "copy:") ? 'c' : !strcmp(name,
        "paste:") ? 'v' : !strcmp(name, "selectAll:") ? 'a' : 'z';
    const unsigned mods = VV_SUPER | (!strcmp(name, "redo:") ? VV_SHIFT : 0u);
    if (!ui) return;
    id event = M0(id, M0(id, CLASS("NSApplication"), "sharedApplication"), "currentEvent");
    if (mac_offered(mac_view_window(self), event)) {
        const VividKeystroke k = mac_stroke(mac_view_window(self)->app, event);
        if (k.key == key && k.modifiers == mods) return;
    }
    vv_menu_key(ui, key, mods);
}

char *mac_paths(id pasteboard) {
    id kinds = M1(id, CLASS("NSArray"), "arrayWithObject:", id, CLASS("NSURL"));
    id only = M2(id, CLASS("NSDictionary"), "dictionaryWithObject:forKey:", id, id,
                 M1(id, CLASS("NSNumber"), "numberWithBool:", BOOL, YES),
                 vv_objc_string("NSPasteboardURLReadingFileURLsOnlyKey"));
    id urls = M2(id, pasteboard, "readObjectsForClasses:options:", id, id, kinds, only);
    const Ulong count = urls ? M0(Ulong, urls, "count") : 0;
    char *out = NULL;
    for (Ulong i = 0; i < count; ++i)
        mac_line(&out, M0(const char *, M1(id, urls, "objectAtIndex:", Ulong, i),
            "fileSystemRepresentation"));
    return out;
}

static CGPoint drag_place(id self, id info) {
    return M2(CGPoint, self, "convertPoint:fromView:", CGPoint, id,
        M0(CGPoint, info, "draggingLocation"), nil);
}

static Ulong drag_over(id self, SEL command, id info) {
    (void)command;
    Vivid *ui = live(self);
    if (!ui) return 0;
    const CGPoint p = drag_place(self, info);
    vivid_drag_files(ui, (float)p.x, (float)p.y, true);
    return 1;
}

static void drag_left(id self, SEL command, id info) {
    (void)command; (void)info;
    Vivid *ui = live(self);
    if (ui) vivid_drag_files(ui, 0, 0, false);
}

static BOOL drop(id self, SEL command, id info) {
    (void)command;
    Vivid *ui = live(self);
    char *list = ui ? mac_paths(M0(id, info, "draggingPasteboard")) : NULL;
    if (!list) { drag_left(self, command, info); return NO; }
    const CGPoint p = drag_place(self, info);
    vivid_drop_files(ui, (float)p.x, (float)p.y, list);
    free(list);
    return YES;
}

/* Draws inside the resize, so the content never lags behind the window's edge. */
static void resize(id self, SEL command, CGSize size) {
    struct objc_super super = {self, objc_getClass("NSView")};
    ((void (*)(struct objc_super *, SEL, CGSize))objc_msgSendSuper)(&super, command, size);
    MacWindow *w = mac_view_window(self);
    if (w && w->ready && !w->closed) mac_window_render(w, true);
}

static void backing(id self, SEL command) {
    struct objc_super super = {self, objc_getClass("NSView")};
    ((void (*)(struct objc_super *, SEL))objc_msgSendSuper)(&super, command);
    MacWindow *w = mac_view_window(self);
    if (w && w->ui) { w->ui->dirty = true; mac_wake(w->app); }
}

static void appearance(id self, SEL command) {
    (void)command;
    MacWindow *w = mac_view_window(self);
    if (!w || w->closed) return;
    const char *name = vv_objc_text(M0(id, M0(id, self, "effectiveAppearance"), "name"));
    vv_appearance(w->app->hub, name && strstr(name, "Dark") != NULL);
    mac_wake(w->app);
}

static BOOL resign(id self, SEL command) {
    (void)command;
    Vivid *ui = live(self);
    if (ui && ui->webs && !ui->building) { vivid_blur(ui); ui->dirty = true; }
    return YES;
}

static void tracking(id self, SEL command) {
    struct objc_super super = {self, objc_getClass("NSView")};
    ((void (*)(struct objc_super *, SEL))objc_msgSendSuper)(&super, command);
    MacWindow *w = mac_view_window(self);
    if (!w) return;
    if (w->tracking) {
        M1(void, self, "removeTrackingArea:", id, w->tracking);
        vv_objc_release(w->tracking);
    }
    enum { ENTER = 1, MOVE = 2, CURSOR = 4, ALWAYS = 0x80, VISIBLE = 0x200 };
    w->tracking = M4(id, M0(id, CLASS("NSTrackingArea"), "alloc"), "initWithRect:options:owner:userInfo:",
        CGRect, Ulong, id, id, CGRectZero, ENTER | MOVE | CURSOR | ALWAYS | VISIBLE, self, nil);
    M1(void, self, "addTrackingArea:", id, w->tracking);
}

static void cursor(id self, SEL command, id event) {
    (void)command; (void)event;
    Vivid *ui = live(self);
    if (ui) mac_set_cursor(ui->cursor);
}

#define ADD(name, function, types) ok &= class_addMethod(c, SEL(name), (IMP)(void (*)(void))(function), types)

bool mac_view_register(void) {
    if (objc_getClass("VividView")) return true;
    Class c = objc_allocateClassPair(objc_getClass("NSView"), "VividView", 0);
    if (!c) return false;
    bool ok = class_addIvar(c, "vivid", sizeof(void *), 3, "^v") && mac_method_register(c);
    ADD("isFlipped", yes, "c@:");
    ADD("acceptsFirstResponder", yes, "c@:");
    ADD("wantsUpdateLayer", yes, "c@:");
    ADD("mouseDownCanMoveWindow", no, "c@:");
    ADD("acceptsFirstMouse:", first_mouse, "c@:@");
    ADD("makeBackingLayer", layer, "@@:");
    ADD("mouseDown:", down, "v@:@");
    ADD("mouseUp:", up, "v@:@");
    ADD("rightMouseDown:", right_down, "v@:@");
    ADD("rightMouseUp:", right_up, "v@:@");
    ADD("otherMouseDown:", other_down, "v@:@");
    ADD("otherMouseUp:", other_up, "v@:@");
    ADD("mouseMoved:", moved, "v@:@");
    ADD("mouseEntered:", moved, "v@:@");
    ADD("mouseDragged:", moved, "v@:@");
    ADD("rightMouseDragged:", moved, "v@:@");
    ADD("otherMouseDragged:", moved, "v@:@");
    ADD("mouseExited:", left, "v@:@");
    ADD("scrollWheel:", wheel, "v@:@");
    ADD("swipeWithEvent:", swipe, "v@:@");
    ADD("performKeyEquivalent:", equivalent, "c@:@");
    ADD("keyDown:", key_down, "v@:@");
    ADD("keyUp:", key_up, "v@:@");
    ADD("flagsChanged:", flags, "v@:@");
    ADD("undo:", edit, "v@:@");
    ADD("redo:", edit, "v@:@");
    ADD("cut:", edit, "v@:@");
    ADD("copy:", edit, "v@:@");
    ADD("paste:", edit, "v@:@");
    ADD("selectAll:", edit, "v@:@");
    ADD("draggingEntered:", drag_over, "Q@:@");
    ADD("draggingUpdated:", drag_over, "Q@:@");
    ADD("draggingExited:", drag_left, "v@:@");
    ADD("performDragOperation:", drop, "c@:@");
    ADD("setFrameSize:", resize, "v@:{CGSize=dd}");
    ADD("viewDidChangeBackingProperties", backing, "v@:");
    ADD("viewDidChangeEffectiveAppearance", appearance, "v@:");
    ADD("updateTrackingAreas", tracking, "v@:");
    ADD("cursorUpdate:", cursor, "v@:@");
    ADD("resignFirstResponder", resign, "c@:");
    objc_registerClassPair(c);
    return ok;
}

id mac_view_create(MacWindow *w, CGRect frame) {
    id view = M0(id, CLASS("VividView"), "alloc");
    object_setInstanceVariable(view, "vivid", w);
    view = M1(id, view, "initWithFrame:", CGRect, frame);
    if (!view) return nil;
    M1(void, view, "setWantsLayer:", BOOL, YES);
    M1(void, view, "setLayerContentsRedrawPolicy:", long, 0);
    M1(void, view, "setAutoresizingMask:", Ulong, 2 | 16);
    M1(void, view, "registerForDraggedTypes:", id,
       M1(id, CLASS("NSArray"), "arrayWithObject:", id, vv_objc_string("public.file-url")));
    return view;
}
#else
typedef int vivid_view_unused;
#endif
