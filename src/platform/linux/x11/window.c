#if defined(__linux__)
#include "x11.h"

#include <unistd.h>

void x11_set(X11Window *w, Atom property, Atom type, int format, const void *data, int count) {
    XChangeProperty(x11_of(w)->display, w->handle, property, type, format, PropModeReplace, data, count);
}

static unsigned pixels(float points, float scale) {
    return (unsigned)fmaxf(1, fminf(roundf(points * scale), 32767));
}

static void limits(X11Window *w, VividSize size, const VividPoint *at) {
    const VividApp *a = &w->base.ui->app;
    const float s = w->base.scale;
    const VividSize least = a->fixed_size ? size : linux_least(a),
        most = a->fixed_size ? size : linux_most(a);
    XSizeHints h = {.flags = PMinSize | PWinGravity | PSize | (at ? USPosition | PPosition : 0),
        .min_width = (int)pixels(least.w, s), .min_height = (int)pixels(least.h, s),
        .win_gravity = NorthWestGravity, .width = (int)pixels(size.w, s), .height = (int)pixels(size.h, s)};
    if (at) { h.x = (int)at->x; h.y = (int)at->y; }
    if (most.w > 0 || most.h > 0) {
        h.flags |= PMaxSize;
        h.max_width = most.w > 0 ? (int)pixels(most.w, s) : 32767;
        h.max_height = most.h > 0 ? (int)pixels(most.h, s) : 32767;
    }
    XSetWMNormalHints(x11_of(w)->display, w->handle, &h);
}

static void describe(X11Window *w, const X11Window *parent) {
    X11 *x = x11_of(w);
    const VividApp *a = &w->base.ui->app;
    const bool popup = a->kind == VV_WINDOW_POPUP, dialog = a->kind == VV_WINDOW_FLOATING && a->fixed_size;
    const char *title = a->title ? a->title : "Vivid", *id = a->id ? a->id : title;
    XClassHint class = {.res_name = (char *)id, .res_class = (char *)id};
    XWMHints hints = {.flags = InputHint | StateHint, .input = True, .initial_state = NormalState};
    Xutf8SetWMProperties(x->display, w->handle, title, title, NULL, 0, NULL, &hints, &class);
    x11_window_title(&w->base, title);
    Atom protocols[] = {ATOM(x, WM_DELETE_WINDOW), ATOM(x, _NET_WM_PING)};
    XSetWMProtocols(x->display, w->handle, protocols, 2);
    const long pid = getpid(), version = 5;
    x11_set(w, ATOM(x, _NET_WM_PID), XA_CARDINAL, 32, &pid, 1);
    x11_set(w, ATOM(x, XdndAware), XA_ATOM, 32, &version, 1);
    const Atom type = popup ? ATOM(x, _NET_WM_WINDOW_TYPE_UTILITY) : dialog ? ATOM(x,
        _NET_WM_WINDOW_TYPE_DIALOG) : ATOM(x, _NET_WM_WINDOW_TYPE_NORMAL);
    x11_set(w, ATOM(x, _NET_WM_WINDOW_TYPE), XA_ATOM, 32, &type, 1);
    x11_window_decorate(&w->base);
    if (parent && a->kind != VV_WINDOW_NORMAL) XSetTransientForHint(x->display, w->handle, parent->handle);
}

static void states(X11Window *w, bool maximized, bool fullscreen) {
    X11 *x = x11_of(w);
    const VividApp *a = &w->base.ui->app;
    Atom all[6];
    int n = 0;
    if (a->kind != VV_WINDOW_NORMAL) all[n++] = ATOM(x, _NET_WM_STATE_ABOVE);
    if (a->kind == VV_WINDOW_POPUP) {
        all[n++] = ATOM(x, _NET_WM_STATE_SKIP_TASKBAR);
        all[n++] = ATOM(x, _NET_WM_STATE_SKIP_PAGER);
    }
    if (maximized) {
        all[n++] = ATOM(x, _NET_WM_STATE_MAXIMIZED_HORZ);
        all[n++] = ATOM(x, _NET_WM_STATE_MAXIMIZED_VERT);
    }
    if (fullscreen) all[n++] = ATOM(x, _NET_WM_STATE_FULLSCREEN);
    x11_set(w, ATOM(x, _NET_WM_STATE), XA_ATOM, 32, all, n);
}

LinuxWindow *x11_window_open(LinuxApp *app, Vivid *ui, LinuxWindow *parent) {
    X11 *x = x11(app);
    X11Window *w = calloc(1, sizeof(*w));
    if (!w) return NULL;
    const VividApp *a = &ui->app;
    const float s = x->scale;
    const VividRect *saved = a->restore;
    VividSize size = {a->width ? (float)a->width : 1024, a->height ? (float)a->height : 720};
    VividPoint at = {0, 0};
    bool placed = false;
    if (saved && saved->w >= 1 && saved->h >= 1) {
        at = (VividPoint){x->primary.x + saved->x * s, x->primary.y + saved->y * s};
        placed = x11_on_screen(x, (VividRect){at.x, at.y, saved->w * s, saved->h * s});
        if (placed && !a->fixed_size) size = (VividSize){saved->w, saved->h};
    }
    if (!placed && parent && !parent->closed) {
        const X11Window *p = (const X11Window *)parent;
        at = (VividPoint){(float)(p->x - p->left) + 28 * s, (float)(p->y - p->top) + 28 * s};
        placed = true;
    }
    VividRect screen;
    if (a->display && !(saved && placed) && x11_find_display(x, a->display, &screen)) {
        at = (VividPoint){roundf(screen.x + (screen.w - size.w * s) / 2),
            roundf(screen.y + (screen.h - size.h * s) / 2)};
        placed = true;
    }
    XVisualInfo deep;
    const bool clear = a->backdrop != VV_BACKDROP_OPAQUE && XMatchVisualInfo(x->display,
        x->screen, 32, TrueColor, &deep);
    Visual *visual = clear ? deep.visual : DefaultVisual(x->display, x->screen);
    w->base = (LinuxWindow){.app = app, .ui = ui, .scale = s, .interval = x->interval,
                            .width = pixels(size.w, s), .height = pixels(size.h, s),
                            .grips = a->frame == VV_FRAME_HIDDEN ? 15 : 0};
    w->visual = visual;
    w->deep = clear;
    w->colormap = XCreateColormap(x->display, x->root, visual, AllocNone);
    w->cursor = VV_CURSOR_ARROW;
    w->x = (int)at.x;
    w->y = (int)at.y;
    XSetWindowAttributes attributes = {.colormap = w->colormap, .bit_gravity = NorthWestGravity,
        .background_pixel = x11_background(w), .event_mask = KeyPressMask | KeyReleaseMask | ButtonPressMask |
        ButtonReleaseMask | PointerMotionMask | EnterWindowMask | LeaveWindowMask | FocusChangeMask |
        StructureNotifyMask | VisibilityChangeMask | PropertyChangeMask | ExposureMask};
    w->handle = XCreateWindow(x->display, x->root, w->x, w->y, w->base.width, w->base.height, 0,
        clear ? 32 : CopyFromParent, InputOutput, visual, CWColormap | CWBitGravity | CWBackPixel |
        CWBorderPixel | CWEventMask, &attributes);
    describe(w, (const X11Window *)parent);
    limits(w, size, placed ? &at : NULL);
    states(w, a->maximized, a->fullscreen);
    x11_method_window(w);
    w->base.lacks = x->lacks;
    XSync(x->display, False); /* The Vulkan surface may use another connection to ask about it. */
    return &w->base;
}

void x11_window_close(LinuxWindow *window) {
    X11Window *w = (X11Window *)window;
    X11 *x = x11_of(w);
    if (x->drop.over == w) x->drop.over = NULL;
    x11_method_drop(w);
    XDestroyWindow(x->display, w->handle);
    XFreeColormap(x->display, w->colormap);
    XFlush(x->display);
    free(w->preedit);
    free(w);
}

void x11_window_title(LinuxWindow *window, const char *title) {
    X11Window *w = (X11Window *)window;
    X11 *x = x11_of(w);
    const size_t n = strlen(title);
    Xutf8SetWMProperties(x->display, w->handle, title, title, NULL, 0, NULL, NULL, NULL);
    x11_set(w, ATOM(x, _NET_WM_NAME), ATOM(x, UTF8_STRING), 8, title, n < 4096 ? (int)n : 4096);
}

static void x11_window_update(X11Window *w) {
    const X11 *x = x11_of(w);
    const float s = w->base.scale;
    linux_state(&w->base, (VividWindowState){
        .frame = {((float)(w->x - w->left) - x->primary.x) / s, ((float)(w->y - w->top) - x->primary.y) / s,
            (float)w->base.width / s, (float)w->base.height / s}, .hidden = !w->shown,
            .minimized = w->shown && w->iconic, .maximized = w->tall && w->wide && !w->fullscreen,
            .fullscreen = w->fullscreen});
}

static void request(X11Window *w, Atom type, const long data[5]) {
    X11 *x = x11_of(w);
    x11_send(x, w->handle, x->root, type, SubstructureNotifyMask | SubstructureRedirectMask, data);
}

static bool able(X11 *x, Atom feature) {
    long all[512];
    for (size_t i = x11_values(x, x->root, ATOM(x, _NET_SUPPORTED), all, 512); i--;)
        if ((Atom)all[i] == feature) return true;
    return false;
}

bool x11_ask(X11Window *w, Atom type, const long data[5]) {
    X11 *x = x11_of(w);
    if (!able(x, type)) return false;
    XUngrabPointer(x->display, x->time ? x->time : CurrentTime);
    request(w, type, data);
    w->base.taken = true;
    return true;
}

static void raise(X11Window *w) {
    X11 *x = x11_of(w);
    const long data[5] = {1, (long)x->time};
    XMapRaised(x->display, w->handle);
    request(w, ATOM(x, _NET_ACTIVE_WINDOW), data);
}

void x11_window_show(LinuxWindow *window) {
    X11Window *w = (X11Window *)window;
    X11 *x = x11_of(w);
    const VividApp *a = &window->ui->app;
    const long never = 0, now = (long)x->time;
    if (!w->opened && (a->unfocused || a->kind == VV_WINDOW_POPUP))
        x11_set(w, ATOM(x, _NET_WM_USER_TIME), XA_CARDINAL, 32, &never, 1);
    else if (now) x11_set(w, ATOM(x, _NET_WM_USER_TIME), XA_CARDINAL, 32, &now, 1);
    if (w->opened) states(w, w->tall && w->wide, w->fullscreen);
    w->shown = w->opened = true;
    XMapWindow(x->display, w->handle);
    x11_window_update(w);
    window->ui->dirty = true;
}

bool x11_window_visible(const LinuxWindow *window) {
    const X11Window *w = (const X11Window *)window;
    return w->shown && w->mapped && !w->iconic && (!window->drawn || !w->obscured);
}

bool x11_window_away(const LinuxWindow *window) {
    const X11Window *w = (const X11Window *)window;
    return !w->shown || w->iconic;
}

static bool change(X11Window *w, long add, Atom first, Atom second) {
    X11 *x = x11_of(w);
    const long data[5] = {add, (long)first, (long)second, 1};
    if (!able(x, first)) return false;
    request(w, ATOM(x, _NET_WM_STATE), data);
    return true;
}

static bool drag(X11Window *w, long direction) {
    X11 *x = x11_of(w);
    const long data[5] = {x->root_x, x->root_y, direction, x->button ? (long)x->button : 1, 1};
    return x11_ask(w, ATOM(x, _NET_WM_MOVERESIZE), data) && (w->moving = true);
}

void x11_window_settle(X11Window *w) {
    X11 *x = x11_of(w);
    const long cancel[5] = {x->root_x, x->root_y, 11, x->button, 1};
    if (w->moving) request(w, ATOM(x, _NET_WM_MOVERESIZE), cancel);
    w->moving = false;
}

bool x11_window_grip(LinuxWindow *window, unsigned e) {
    const bool top = e & VV_EDGE_TOP, bottom = e & VV_EDGE_BOTTOM, left = e & VV_EDGE_LEFT,
        right = e & VV_EDGE_RIGHT;
    return drag((X11Window *)window, top ? (left ? 0 : right ? 2 : 1) :
        bottom ? (left ? 6 : right ? 4 : 5) : right ? 3 : 7);
}

bool x11_window_command(LinuxWindow *window, VividCommand command) {
    X11Window *w = (X11Window *)window;
    X11 *x = x11_of(w);
    const VividApp *a = &window->ui->app;
    switch (command) {
        case VV_WINDOW_HIDE:
            XWithdrawWindow(x->display, w->handle, x->screen);
            w->shown = false;
            x11_window_update(w);
            return true;
        case VV_WINDOW_SHOW: case VV_WINDOW_RAISE:
            if (!w->shown) x11_window_show(window);
            raise(w);
            return true;
        case VV_WINDOW_MINIMIZE: return w->shown && XIconifyWindow(x->display, w->handle, x->screen);
        case VV_WINDOW_ZOOM:
            if (a->fixed_size || a->kind == VV_WINDOW_POPUP) return false;
            return change(w, !(w->tall && w->wide), ATOM(x, _NET_WM_STATE_MAXIMIZED_HORZ),
                ATOM(x, _NET_WM_STATE_MAXIMIZED_VERT));
        case VV_WINDOW_FULLSCREEN: return change(w, !w->fullscreen, ATOM(x, _NET_WM_STATE_FULLSCREEN), None);
        case VV_WINDOW_DRAG: return drag(w, 8);
        default: return false;
    }
}

bool x11_window_frame(LinuxWindow *window, const VividRect *frame, bool move, bool resize) {
    X11Window *w = (X11Window *)window;
    X11 *x = x11_of(w);
    if (resize) {
        limits(w, (VividSize){frame->w, frame->h}, NULL);
        XResizeWindow(x->display, w->handle, pixels(frame->w, window->scale),
            pixels(frame->h, window->scale));
    }
    if (move) XMoveWindow(x->display, w->handle, (int)(x->primary.x + frame->x * window->scale),
                          (int)(x->primary.y + frame->y * window->scale));
    return true;
}

void x11_window_rescale(X11Window *w) {
    X11 *x = x11_of(w);
    const VividSize size = {(float)w->base.width / w->base.scale, (float)w->base.height / w->base.scale};
    w->base.interval = x->interval;
    w->base.scale = x->scale;
    w->base.ui->dirty = true;
    limits(w, size, NULL);
    if (!w->tall && !w->wide && !w->fullscreen) {
        linux_resized(&w->base, pixels(size.w, x->scale), pixels(size.h, x->scale), x->scale);
        XResizeWindow(x->display, w->handle, w->base.width, w->base.height);
    }
    x11_window_refit(&w->base);
}

static void configured(X11Window *w, XEvent e) {
    X11 *x = x11_of(w);
    while (XCheckTypedWindowEvent(x->display, w->handle, ConfigureNotify, &e)) {}
    const XConfigureEvent *c = &e.xconfigure;
    Window child;
    if (c->send_event) { w->x = c->x; w->y = c->y; }
    else XTranslateCoordinates(x->display, w->handle, x->root, 0, 0, &w->x, &w->y, &child);
    if (c->width > 0 && c->height > 0)
        linux_resized(&w->base, (unsigned)c->width, (unsigned)c->height, w->base.scale);
    if (w->shadowed && w->blurred) x11_window_backdrop(&w->base);
}

static void changed(X11Window *w, Atom property) {
    X11 *x = x11_of(w);
    long v[32];
    if (property == ATOM(x, _NET_FRAME_EXTENTS)) {
        if (x11_values(x, w->handle, property, v, 4) != 4) return;
        w->left = (int)v[0]; w->right = (int)v[1]; w->top = (int)v[2]; w->bottom = (int)v[3];
    } else if (property == ATOM(x, _NET_WM_STATE) || property == ATOM(x, WM_STATE)) {
        const size_t n = x11_values(x, w->handle, ATOM(x, _NET_WM_STATE), v, 32);
        long state = NormalState;
        w->tall = w->wide = w->fullscreen = w->iconic = false;
        for (size_t i = 0; i < n; ++i) {
            const Atom a = (Atom)v[i];
            w->tall |= a == ATOM(x, _NET_WM_STATE_MAXIMIZED_VERT);
            w->wide |= a == ATOM(x, _NET_WM_STATE_MAXIMIZED_HORZ);
            w->fullscreen |= a == ATOM(x, _NET_WM_STATE_FULLSCREEN);
            w->iconic |= a == ATOM(x, _NET_WM_STATE_HIDDEN);
        }
        x11_values(x, w->handle, ATOM(x, WM_STATE), &state, 1);
        w->iconic |= state == IconicState;
        x11_window_tiles(w);
    } else if (property == ATOM(x, _GTK_EDGE_CONSTRAINTS)) x11_window_constraints(w);
    else return;
    x11_window_update(w);
}

void x11_window_event(X11Window *w, const XEvent *e) {
    switch (e->type) {
        case DestroyNotify: w->base.closed = true; return;
        case MapNotify: w->mapped = true; w->obscured = false; break;
        case UnmapNotify: w->mapped = false; linux_gone(&w->base); break;
        case VisibilityNotify: w->obscured = e->xvisibility.state == VisibilityFullyObscured; return;
        case Expose: w->base.ui->dirty = true; return;
        case ConfigureNotify: configured(w, *e); break;
        case PropertyNotify: changed(w, e->xproperty.atom); return;
        default: return;
    }
    x11_window_update(w);
}
#else
typedef int vivid_x11_window_unused;
#endif
