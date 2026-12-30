#if defined(__linux__)
#include "x11.h"
#include "../library.h"

#include <X11/XKBlib.h>
#include <X11/Xresource.h>

/* Other clients close their windows at any time, so an error is never fatal. */
static int ignore(Display *display, XErrorEvent *event) { (void)display; (void)event; return 0; }

static void (*on_lost)(Display *, void (*)(Display *, void *), void *);
static void lost(Display *display, void *data) { (void)display; (void)data; }
static int broken(Display *display) { (void)display; return 0; }

void x11_guard(Display *display, void (*handler)(Display *, void *), void *data) {
    if (!on_lost) return;
    XSetIOErrorHandler(broken);
    on_lost(display, handler, data);
}

X11Window *x11_find(const LinuxApp *app, Window handle) {
    for (unsigned i = 0; i < app->count; ++i) {
        X11Window *w = (X11Window *)app->windows[i];
        if (w->handle == handle) return w;
    }
    return NULL;
}

static void close_display(LinuxApp *app) {
    X11 *x = app->link;
    if (!x) return;
    /* Xlib frees its locks when the program ends, so no other thread may still use it. */
    if (!x11_films_close(x)) { app->link = NULL; return; }
    x11_serve_close(x);
    linux_clip_drop(x->clips[0]);
    linux_clip_drop(x->clips[1]);
    x11_method_close(x);
    x11_cursors_free(x);
    if (x->helper) XDestroyWindow(x->display, x->helper);
    XCloseDisplay(x->display);
    free(x);
    app->link = NULL;
}

static bool open_display(LinuxApp *app) {
#define X11_NAME(name) #name,
    static const char *const names[] = {X11_ATOMS(X11_NAME) "text/plain", "text/plain;charset=utf-8",
                                        "text/uri-list", LINUX_HINT};
    XInitThreads(); /* The Vulkan driver presents from a thread of its own. */
    Display *display = XOpenDisplay(NULL);
    X11 *x = display ? calloc(1, sizeof(*x)) : NULL;
    if (!x) {
        if (display) XCloseDisplay(display);
        return false;
    }
    const LinuxSymbol losing[] = {{"XSetIOErrorExitHandler", &on_lost}};
    if (!linux_library("libX11.so.6", losing, 1)) on_lost = NULL;
    x11_guard(display, lost, NULL);
    vv_lock_open(&x->films.lock);
    vv_signal_open(&x->films.empty);
    app->link = x;
    x->display = display;
    x->screen = DefaultScreen(display);
    x->root = RootWindow(display, x->screen);
    XSetErrorHandler(ignore);
    char *list[ATOM_COUNT];
    for (unsigned i = 0; i < ATOM_COUNT; ++i) list[i] = (char *)names[i];
    XInternAtoms(display, list, ATOM_COUNT, False, x->atoms);
    XSetWindowAttributes a = {.event_mask = PropertyChangeMask, .override_redirect = True};
    x->helper = XCreateWindow(display, x->root, -1, -1, 1, 1, 0, 0, InputOnly, CopyFromParent,
        CWEventMask | CWOverrideRedirect, &a);
    XSelectInput(display, x->root, PropertyChangeMask | StructureNotifyMask);
    int opcode, error, major = XkbMajorVersion, minor = XkbMinorVersion;
    if (XkbQueryExtension(display, &opcode, &x->keys, &error, &major, &minor)) {
        XkbSetDetectableAutoRepeat(display, True, NULL);
        enum { STATE = XkbModifierStateMask | XkbGroupStateMask };
        XkbSelectEventDetails(display, XkbUseCoreKbd, XkbStateNotify, STATE, STATE);
        XkbStateRec now;
        if (!XkbGetState(display, XkbUseCoreKbd, &now)) x->group = now.group;
    } else x->keys = -1;
    x->scale = x11_scale(x);
    x11_screen(x);
    x11_able(app);
    x11_method_open(app);
    x11_keyboard_changed(app);
    return true;
}

static bool prepare(LinuxApp *app, struct pollfd *poll) {
    X11 *x = x11(app);
    XFlush(x->display);
    *poll = (struct pollfd){.fd = ConnectionNumber(x->display), .events = POLLIN};
    return !XEventsQueued(x->display, QueuedAlready);
}

static void root(LinuxApp *app, const XPropertyEvent *e) {
    X11 *x = x11(app);
    if (e->atom == ATOM(x, _NET_SUPPORTED)) x11_able(app);
    if (e->atom != XA_RESOURCE_MANAGER) return;
    const float scale = x11_scale(x);
    if (scale == x->scale) return;
    x->scale = scale;
    x11_cursors_free(x);
    for (unsigned i = 0; i < app->count; ++i)
        if (!app->windows[i]->closed) x11_window_rescale((X11Window *)app->windows[i]);
}

static void message(LinuxApp *app, X11Window *w, XClientMessageEvent *e) {
    X11 *x = x11(app);
    if (!w || x11_drop(app, w, e) || e->message_type != ATOM(x, WM_PROTOCOLS)) return;
    const Atom kind = (Atom)e->data.l[0];
    if (kind == ATOM(x, WM_DELETE_WINDOW)) linux_ask(&w->base);
    if (kind == ATOM(x, _NET_WM_PING)) {
        XEvent reply = {.xclient = *e};
        reply.xclient.window = x->root;
        XSendEvent(x->display, x->root, False, SubstructureNotifyMask | SubstructureRedirectMask, &reply);
    }
}

static void handle(LinuxApp *app, XEvent *e) {
    X11 *x = x11(app);
    if (e->type == x->keys) {
        const XkbEvent *k = (const XkbEvent *)e;
        if (k->any.xkb_type != XkbStateNotify) return;
        x11_modifiers(app, k->state.mods | (unsigned)k->state.locked_mods);
        if (x->group == (unsigned)k->state.group) return;
        x->group = (unsigned)k->state.group;
        x11_keyboard_changed(app);
        return;
    }
    if (XFilterEvent(e, None)) {
        X11Window *to = e->type == KeyPress ? x11_find(app, e->xkey.window) : NULL;
        if (to) to->pending = true;
        if (e->type == KeyPress || e->type == KeyRelease) x11_method_busy(x);
        return;
    }
    if (e->type == ConfigureNotify && e->xconfigure.window == x->root) { x11_screen(x); return; }
    X11Window *w = x11_find(app, e->xany.window);
    switch (e->type) {
        case MappingNotify:
            XRefreshKeyboardMapping(&e->xmapping);
            if (e->xmapping.request == MappingKeyboard) x11_keyboard_changed(app);
            return;
        case SelectionRequest: case SelectionClear: x11_serve(x, e); return;
        case PropertyNotify:
            if (e->xproperty.window == x->root) root(app, &e->xproperty);
            else if (!w) x11_serve(x, e);
            break;
        case ClientMessage: message(app, w && !w->base.closed ? w : NULL, &e->xclient); return;
        default: break;
    }
    if (!w || w->base.closed) return;
    x11_window_event(w, e);
    x11_input(w, e);
    x11_method_settle(w, e->type == ButtonPress);
}

static bool dispatch(LinuxApp *app, short events) {
    X11 *x = x11(app);
    if (events & (POLLERR | POLLHUP | POLLNVAL)) return false;
    while (!app->stopped && XPending(x->display)) {
        XEvent e;
        XNextEvent(x->display, &e);
        handle(app, &e);
    }
    return true;
}

static double tick(LinuxApp *app, double now) {
    return fmin(x11_serve_tick(x11(app), now), x11_method_tick(app));
}

static VkResult surface(VkInstance instance, void *window, VkSurfaceKHR *out) {
    const X11Window *w = window;
    const VkXlibSurfaceCreateInfoKHR info = {.sType = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR,
                                             .dpy = x11_of(w)->display, .window = w->handle};
    return vkCreateXlibSurfaceKHR(instance, &info, NULL, out);
}

static void drawing(LinuxWindow *w) { (void)w; }
static void drew(LinuxWindow *w, bool submitted) { (void)w; (void)submitted; }

static char *parent(LinuxWindow *w) {
    char text[32];
    snprintf(text, sizeof(text), "x11:%lx", ((X11Window *)w)->handle);
    return vv_strdup(text);
}

const LinuxBackend linux_x11 = {
    .extension = VK_KHR_XLIB_SURFACE_EXTENSION_NAME, .surface = surface, .open = open_display,
    .close = close_display, .prepare = prepare, .dispatch = dispatch, .tick = tick,
    .window_open = x11_window_open, .window_show = x11_window_show, .window_close = x11_window_close,
    .visible = x11_window_visible, .away = x11_window_away, .drawing = drawing, .drew = drew,
    .command = x11_window_command, .grip = x11_window_grip, .frame = x11_window_frame,
    .title = x11_window_title, .displays = x11_displays, .cursor = x11_cursor, .caret = x11_method_caret,
    .offer = x11_offer, .offered = x11_offered, .receive = x11_receive, .handle = parent,
    .capture = x11_capture, .decorate = x11_window_decorate, .refit = x11_window_refit,
    .menu = x11_window_menu, .backdrop = x11_window_backdrop, .native = x11_window_native,
    .named = x11_window_named, .display = x11_window_display, .order = x11_windows,
    .keyboard = x11_keyboard, .key_at = x11_key_at,
};
#else
typedef int vivid_x11_app_unused;
#endif
