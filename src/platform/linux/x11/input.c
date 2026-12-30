#if defined(__linux__)
#include "x11.h"

#include <X11/XKBlib.h>

static unsigned modifiers(unsigned state) {
    return (state & ShiftMask ? VV_SHIFT : 0u) | (state & ControlMask ? VV_CONTROL : 0u) |
        (state & Mod1Mask ? VV_ALT : 0u) | (state & Mod4Mask ? VV_SUPER : 0u) |
        (state & LockMask ? VV_CAPS : 0u);
}

void x11_modifiers(LinuxApp *app, unsigned state) {
    for (unsigned i = 0; i < app->count; ++i) {
        Vivid *ui = linux_live(app->windows[i]);
        if (ui && ui->shown.active) { vivid_modifiers(ui, modifiers(state)); return; }
    }
}

static VividKeyboardKey key(X11 *x, const XKeyEvent *e) {
    KeySym sym = NoSymbol;
    unsigned used;
    const KeyCode code = (KeyCode)e->keycode;
    XkbLookupKeySym(x->display, code, e->state, &used, &sym);
    if (sym >= 0xff80 && sym <= 0xffbd) return linux_key((uint32_t)sym);
    const unsigned group = XkbGroupForCoreState(e->state);
    VividKeyboardKey found = linux_key((uint32_t)XkbKeycodeToKeysym(x->display, code, group, 0));
    for (unsigned i = 0; !found && i < 4; ++i)
        found = linux_key((uint32_t)XkbKeycodeToKeysym(x->display, code, i, 0));
    return found || !sym ? found : linux_key_place(code);
}

static uint32_t character(const X11Window *w, const XKeyEvent *e, unsigned state) {
    enum { GROUPS = 3 << 13, LEVEL3 = Mod5Mask };
    XKeyEvent bare = *e;
    char text[16];
    const char *p = text;
    KeySym sym;
    Status status;
    if (!w->ic || !e->keycode) return 0;
    bare.type = KeyPress;
    bare.state = e->state & (GROUPS | state);
    const int n = Xutf8LookupString(w->ic, &bare, text, sizeof(text) - 1, &sym, &status);
    if (n <= 0 || (status != XLookupChars && status != XLookupBoth)) return 0;
    text[n] = 0;
    return vv_utf8(&p);
}

bool x11_keyboard(LinuxApp *app, VividKeyboardLayout *out) {
    X11 *x = x11(app);
    const XkbDescPtr map = x->keys >= 0 ? XkbAllocKeyboard() : NULL;
    if (map && !XkbGetNames(x->display, XkbGroupNamesMask, map) && map->names && x->group < XkbNumKbdGroups &&
            map->names->groups[x->group]) {
        char *name = XGetAtomName(x->display, map->names->groups[x->group]);
        vv_layout_set(out, name, name);
        if (name) XFree(name);
    }
    if (map) XkbFreeKeyboard(map, 0, True);
    return out->id[0] != 0;
}

void x11_keyboard_changed(LinuxApp *app) {
    X11 *x = x11(app);
    VividKeyboardLayout now = {0};
    const uint64_t before = x->layout;
    x->layout = x11_keyboard(app, &now) ? vv_hash(1, now.id, strlen(now.id)) : 0;
    if (before && x->layout != before) vv_keyboard_changed(app->hub);
}

uint32_t x11_key_at(LinuxApp *app, uint32_t code) {
    const X11Window *w = app->count ? (const X11Window *)app->windows[0] : NULL;
    if (!w) return 0;
    const XKeyEvent e = {.type = KeyPress, .display = x11(app)->display, .window = w->handle, .keycode = code,
        .state = x11(app)->group << 13};
    return character(w, &e, 0);
}

static VividKeystroke stroke(X11Window *w, const XKeyEvent *e) {
    X11 *x = x11_of(w);
    if (!e->keycode) return (VividKeystroke){0};
    return (VividKeystroke){.key = key(x, e), .modifiers = modifiers(e->state),
        .repeat = x->down == e->keycode, .base = character(w, e, 0),
        .typed = character(w, e, ShiftMask | Mod5Mask), .position = vv_scan_place(e->keycode - 8)};
}

static void press(X11Window *w, XKeyEvent *e) {
    char small[64], *text = small;
    KeySym sym;
    Status status = XLookupNone;
    int n;
    if (w->ic) {
        n = Xutf8LookupString(w->ic, e, small, sizeof(small) - 1, &sym, &status);
        if (status == XBufferOverflow) {
            text = malloc((size_t)n + 1);
            if (!text) return;
            n = Xutf8LookupString(w->ic, e, text, n, &sym, &status);
        }
        if (status != XLookupChars && status != XLookupBoth) n = 0;
    } else {
        n = XLookupString(e, small, sizeof(small) - 1, &sym, NULL);
        if (n > 0 && (unsigned char)small[0] >= 0x80) {
            const uint32_t c = (unsigned char)small[0];
            n = (int)vv_encode(c, small);
        }
    }
    const bool commit = !e->keycode;
    w->pending = false;
    if (commit && !x11_method_commit(w)) n = 0;
    text[n > 0 ? n : 0] = 0;
    VividKeystroke k = stroke(w, e);
    if (e->keycode) x11_of(w)->down = e->keycode;
    if (n > 0) k.text = text;
    linux_key_down(&w->base, k);
    if (text != small) free(text);
}

static void button(X11Window *w, const XButtonEvent *e) {
    X11 *x = x11_of(w);
    const float s = w->base.scale, px = (float)e->x / s, py = (float)e->y / s, notch = 40;
    const bool down = e->type == ButtonPress;
    const unsigned mods = modifiers(e->state);
    if (e->button >= 4 && e->button <= 7) {
        const float by = e->button == 4 || e->button == 6 ? -notch : notch;
        if (down)
            linux_wheel(&w->base, (VividWheel){.x = px, .y = py, .dx = e->button > 5 ? by : 0,
                .dy = e->button > 5 ? 0 : by, .modifiers = mods});
        return;
    }
    static const VividButton buttons[] = {[1] = VV_PRIMARY, [2] = VV_MIDDLE, [3] = VV_SECONDARY,
        [8] = VV_BACK, [9] = VV_FORWARD};
    if (e->button >= sizeof(buttons) / sizeof(*buttons) || !buttons[e->button]) return;
    if (down) { x->button = e->button; w->moving = false; }
    else x11_window_settle(w);
    linux_pointer(&w->base, (VividPointer){.kind = down ? VV_POINTER_DOWN : VV_POINTER_UP, .x = px, .y = py,
                                          .button = buttons[e->button], .modifiers = mods});
    if (!down && (e->x < 0 || e->y < 0 || e->x >= (int)w->base.width || e->y >= (int)w->base.height))
        linux_left(&w->base);
}

static void pointer(X11 *x, Time time, int root_x, int root_y) {
    x->time = time;
    x->root_x = root_x;
    x->root_y = root_y;
}

void x11_input(X11Window *w, XEvent *e) {
    X11 *x = x11_of(w);
    switch (e->type) {
        case KeyPress: x->time = e->xkey.time ? e->xkey.time : x->time; press(w, &e->xkey); return;
        case KeyRelease: {
            Vivid *ui = linux_live(&w->base);
            VividKeystroke s = stroke(w, &e->xkey);
            const VividKeyboardKey k = vv_typed(&s).key;
            if (x->down == e->xkey.keycode) x->down = 0;
            if (ui && k) vivid_key_up(ui, k, modifiers(e->xkey.state));
            return;
        }
        case ButtonPress: case ButtonRelease:
            pointer(x, e->xbutton.time, e->xbutton.x_root, e->xbutton.y_root);
            button(w, &e->xbutton);
            return;
        case MotionNotify:
            if (!(e->xmotion.state & (Button1Mask | Button2Mask | Button3Mask))) w->moving = false;
            pointer(x, e->xmotion.time, e->xmotion.x_root, e->xmotion.y_root);
            linux_pointer(&w->base, (VividPointer){.kind = VV_POINTER_MOVE,
                .x = (float)e->xmotion.x / w->base.scale, .y = (float)e->xmotion.y / w->base.scale,
                .modifiers = modifiers(e->xmotion.state)});
            return;
        case EnterNotify:
            if (e->xcrossing.mode == NotifyNormal)
                linux_pointer(&w->base, (VividPointer){.kind = VV_POINTER_MOVE,
                    .x = (float)e->xcrossing.x / w->base.scale, .y = (float)e->xcrossing.y / w->base.scale,
                    .modifiers = modifiers(e->xcrossing.state)});
            return;
        case LeaveNotify: if (e->xcrossing.mode != NotifyGrab) linux_left(&w->base); return;
        case FocusIn: case FocusOut:
            if (e->xfocus.mode == NotifyGrab || e->xfocus.mode == NotifyUngrab ||
                    e->xfocus.detail == NotifyPointer) return;
            x->down = 0;
            linux_active(&w->base, e->type == FocusIn);
            return;
        default: return;
    }
}
#else
typedef int vivid_x11_input_unused;
#endif
