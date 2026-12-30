#if defined(__linux__)
#include "x11.h"

static unsigned long channel(float value, unsigned long mask) {
    if (!mask) return 0;
    const unsigned long low = mask & (~mask + 1);
    return (unsigned long)(vv_clamp(value, 0, 1) * (float)(mask / low) + 0.5f) * low;
}

unsigned long x11_background(const X11Window *w) {
    const VividApp *a = &w->base.ui->app;
    if (a->backdrop != VV_BACKDROP_OPAQUE) return 0;
    const unsigned long color = channel(a->clear.r, w->visual->red_mask) | channel(a->clear.g,
        w->visual->green_mask) | channel(a->clear.b, w->visual->blue_mask);
    return w->deep ? color | 0xff000000ul : color;
}

static void shadow(X11Window *w) {
    X11 *x = x11_of(w);
    const float s = w->base.scale;
    const long sides[4] = {(long)roundf(linux_shadow(&w->base, VV_EDGE_LEFT) * s),
        (long)roundf(linux_shadow(&w->base, VV_EDGE_RIGHT) * s),
        (long)roundf(linux_shadow(&w->base, VV_EDGE_TOP) * s),
        (long)roundf(linux_shadow(&w->base, VV_EDGE_BOTTOM) * s)};
    const bool any = linux_own(&w->base) && w->base.inset > 0;
    if (any) x11_set(w, ATOM(x, _GTK_FRAME_EXTENTS), XA_CARDINAL, 32, sides, 4);
    else if (w->shadowed) XDeleteProperty(x->display, w->handle, ATOM(x, _GTK_FRAME_EXTENTS));
    w->shadowed = any;
}

static void blur(X11Window *w) {
    X11 *x = x11_of(w);
    const float s = w->base.scale, left = linux_shadow(&w->base, VV_EDGE_LEFT) * s,
        top = linux_shadow(&w->base, VV_EDGE_TOP) * s;
    const long inner[4] = {(long)left, (long)top,
        (long)((float)w->base.width - left - linux_shadow(&w->base, VV_EDGE_RIGHT) * s),
        (long)((float)w->base.height - top - linux_shadow(&w->base, VV_EDGE_BOTTOM) * s)};
    const bool wanted = w->base.ui->app.backdrop == VV_BACKDROP_BLURRED;
    if (wanted)
        x11_set(w, ATOM(x, _KDE_NET_WM_BLUR_BEHIND_REGION), XA_CARDINAL, 32, inner, w->shadowed ? 4 : 0);
    else if (w->blurred) XDeleteProperty(x->display, w->handle, ATOM(x, _KDE_NET_WM_BLUR_BEHIND_REGION));
    w->blurred = wanted;
}

void x11_window_refit(LinuxWindow *window) {
    X11Window *w = (X11Window *)window;
    shadow(w);
    if (window->ui->app.backdrop == VV_BACKDROP_BLURRED) blur(w);
}

void x11_window_decorate(LinuxWindow *window) {
    X11Window *w = (X11Window *)window;
    X11 *x = x11_of(w);
    const VividApp *a = &window->ui->app;
    const bool popup = a->kind == VV_WINDOW_POPUP;
    enum { FUNCTIONS = 1, DECORATIONS = 2, RESIZE = 2, MOVE = 4, MINIMIZE = 8, MAXIMIZE = 16, CLOSE = 32 };
    const long motif[5] = {FUNCTIONS | DECORATIONS,
        (a->no_move ? 0 : MOVE) | CLOSE | (a->fixed_size || popup ? 0 : RESIZE | MAXIMIZE) |
        (a->no_minimize || popup ? 0 : MINIMIZE), !linux_undecorated(a), 0, 0};
    x11_set(w, ATOM(x, _MOTIF_WM_HINTS), ATOM(x, _MOTIF_WM_HINTS), 32, motif, 5);
    x11_window_refit(window);
}

bool x11_window_backdrop(LinuxWindow *window) {
    X11Window *w = (X11Window *)window;
    if (window->ui->app.backdrop != VV_BACKDROP_OPAQUE && !w->deep) return false;
    XSetWindowBackground(x11_of(w)->display, w->handle, x11_background(w));
    blur(w);
    return true;
}

bool x11_window_menu(LinuxWindow *window, VividPoint at) {
    X11Window *w = (X11Window *)window;
    const long pointer = 2;
    const long data[5] = {pointer, w->x + (long)(vv_clamp(at.x, -32767, 32767) * window->scale),
                          w->y + (long)(vv_clamp(at.y, -32767, 32767) * window->scale)};
    return x11_ask(w, ATOM(x11_of(w), _GTK_SHOW_WINDOW_MENU), data);
}

void x11_window_named(LinuxWindow *window) {
    X11Window *w = (X11Window *)window;
    char *id = (char *)(uintptr_t)linux_id(window);
    XSetClassHint(x11_of(w)->display, w->handle, &(XClassHint){.res_name = id, .res_class = id});
}

void x11_window_native(const LinuxWindow *window, VividNative *out) {
    const X11Window *w = (const X11Window *)window;
    const X11 *x = x11_of(w);
    *out = (VividNative){.kind = VV_NATIVE_X11, .display = x->display, .id = w->handle,
                         .visual = XVisualIDFromVisual(w->visual), .screen = x->screen};
}

void x11_window_tiles(X11Window *w) {
    const unsigned tall = w->tall ? VV_EDGE_TOP | VV_EDGE_BOTTOM : 0,
        wide = w->wide ? VV_EDGE_LEFT | VV_EDGE_RIGHT : 0;
    const unsigned tiled = w->fullscreen ? 15 : tall | wide | w->constraints;
    if (tiled == w->base.tiled) return;
    w->base.tiled = tiled;
    w->base.ui->dirty = true;
    if (w->shadowed) x11_window_refit(&w->base);
}

void x11_window_constraints(X11Window *w) {
    X11 *x = x11_of(w);
    enum { TOP = 1, RIGHT = 1 << 2, BOTTOM = 1 << 4, LEFT = 1 << 6 };
    long bits = 0;
    x11_values(x, w->handle, ATOM(x, _GTK_EDGE_CONSTRAINTS), &bits, 1);
    w->constraints = (bits & TOP ? (unsigned)VV_EDGE_TOP : 0) | (bits & RIGHT ? (unsigned)VV_EDGE_RIGHT : 0) |
        (bits & BOTTOM ? (unsigned)VV_EDGE_BOTTOM : 0) | (bits & LEFT ? (unsigned)VV_EDGE_LEFT : 0);
    x11_window_tiles(w);
}

void x11_able(LinuxApp *app) {
    X11 *x = x11(app);
    const struct { Atom atom; unsigned what; } wanted[] = {
        {ATOM(x, _GTK_SHOW_WINDOW_MENU), LINUX_MENU}, {ATOM(x, _NET_WM_STATE_HIDDEN), LINUX_MINIMIZE},
        {ATOM(x, _NET_WM_STATE_MAXIMIZED_VERT), LINUX_MAXIMIZE},
        {ATOM(x, _NET_WM_STATE_FULLSCREEN), LINUX_FULLSCREEN},
    };
    long all[512];
    unsigned lacks = LINUX_MENU | LINUX_MINIMIZE | LINUX_MAXIMIZE | LINUX_FULLSCREEN;
    for (size_t i = x11_values(x, x->root, ATOM(x, _NET_SUPPORTED), all, 512); i--;)
        for (unsigned k = 0; k < 4; ++k) if ((Atom)all[i] == wanted[k].atom) lacks &= ~wanted[k].what;
    x->lacks = lacks;
    for (unsigned i = 0; i < app->count; ++i) {
        app->windows[i]->lacks = lacks;
        app->windows[i]->ui->dirty = true;
    }
}

static bool listed(Vivid **out, size_t count, const Vivid *ui) {
    for (size_t i = 0; i < count; ++i) if (out[i] == ui) return true;
    return false;
}

size_t x11_windows(LinuxApp *app, Vivid **out, size_t capacity) {
    X11 *x = x11(app);
    Atom type;
    int format;
    size_t count = 0, used = 0;
    uint8_t *data = x11_property(x, x->root, ATOM(x, _NET_CLIENT_LIST_STACKING), false,
        &type, &format, &count);
    const long *all = (const long *)(const void *)data;
    Vivid **found = data && format == 32 ? calloc(app->count, sizeof(*found)) : NULL;
    if (!found) { free(data); return 0; }
    for (size_t i = count; i-- && used < app->count;) {
        const X11Window *w = x11_find(app, (Window)all[i]);
        if (w && !w->base.closed && !w->base.release && !listed(found, used, w->base.ui))
            found[used++] = w->base.ui;
    }
    for (unsigned i = 0; i < app->count && used < app->count; ++i)
        if (!app->windows[i]->closed && !app->windows[i]->release &&
                !listed(found, used, app->windows[i]->ui))
            found[used++] = app->windows[i]->ui;
    for (size_t i = 0; i < used && i < capacity; ++i) out[i] = found[i];
    free(found);
    free(data);
    return used;
}
#else
typedef int vivid_x11_frame_unused;
#endif
