#if defined(__linux__)
#include "x11.h"

enum { MOST = 256 * 1024 * 1024 };
static const double patience = 2;

typedef struct { X11 *x; Atom selection, target; } Wanted;

static Bool answer(Display *display, XEvent *e, XPointer data) {
    const Wanted *w = (const Wanted *)(void *)data;
    (void)display;
    return e->type == SelectionNotify && e->xselection.requestor == w->x->helper &&
           e->xselection.selection == w->selection && e->xselection.target == w->target;
}

static Bool arrived(Display *display, XEvent *e, XPointer data) {
    const Wanted *w = (const Wanted *)(void *)data;
    (void)display;
    return e->type == PropertyNotify && e->xproperty.window == w->x->helper &&
           e->xproperty.atom == ATOM(w->x, VIVID_SELECTION) && e->xproperty.state == PropertyNewValue;
}

static bool await(X11 *x, Bool (*match)(Display *, XEvent *, XPointer), Wanted *wanted, XEvent *e) {
    const double until = vv_now() + patience;
    while (!XCheckIfEvent(x->display, e, match, (XPointer)wanted)) {
        XEvent other;
        /* The other client may wait for one of our selections before it answers. */
        while (XCheckTypedWindowEvent(x->display, x->helper, SelectionRequest, &other)) x11_serve(x, &other);
        XFlush(x->display);
        const double left = until - vv_now();
        struct pollfd p = {.fd = ConnectionNumber(x->display), .events = POLLIN};
        if (left <= 0) return false;
        if (XEventsQueued(x->display, QueuedAfterReading) &&
                XCheckIfEvent(x->display, e, match, (XPointer)wanted)) return true;
        if (poll(&p, 1, (int)(left * 1000) + 1) > 0 && p.revents & (POLLERR | POLLHUP)) return false;
    }
    return true;
}

static Bool stamped(Display *display, XEvent *e, XPointer data) {
    const Wanted *w = (const Wanted *)(void *)data;
    (void)display;
    return e->type == PropertyNotify && e->xproperty.window == w->x->helper &&
           e->xproperty.atom == ATOM(w->x, _NET_WM_USER_TIME);
}

static Time now(X11 *x) {
    Wanted wanted = {.x = x};
    XEvent e;
    XChangeProperty(x->display, x->helper, ATOM(x, _NET_WM_USER_TIME), XA_CARDINAL, 32, PropModeAppend,
        (const unsigned char *)"", 0);
    return await(x, stamped, &wanted, &e) ? e.xproperty.time : CurrentTime;
}

bool x11_offer(LinuxApp *app, LinuxClip *clip, bool primary) {
    X11 *x = x11(app);
    const Atom selection = primary ? XA_PRIMARY : ATOM(x, CLIPBOARD);
    const Time time = now(x);
    XSetSelectionOwner(x->display, selection, x->helper, time);
    if (XGetSelectionOwner(x->display, selection) != x->helper) { linux_clip_drop(clip); return false; }
    linux_clip_drop(x->clips[primary]);
    x->clips[primary] = clip;
    x->owned[primary] = time;
    return true;
}

LinuxClip *x11_offered(LinuxApp *app, bool primary) { return x11(app)->clips[primary]; }

static uint8_t *parts(X11 *x, Wanted *wanted, size_t *bytes) {
    uint8_t *out = NULL;
    size_t used = 0;
    const double until = vv_now() + LINUX_TRANSFER;
    for (XEvent e; vv_now() < until && await(x, arrived, wanted, &e);) {
        Atom type;
        int format;
        size_t count;
        uint8_t *part = x11_property(x, x->helper, ATOM(x, VIVID_SELECTION), true, &type, &format, &count);
        const size_t size = count * (format == 32 ? sizeof(long) : (size_t)format / 8);
        if (type == None) { free(part); continue; }
        if (!size) { free(part); *bytes = used; return out; }
        uint8_t *grown = part && used + size < MOST ? realloc(out, used + size + 1) : NULL;
        if (!grown) { free(part); break; }
        out = grown;
        memcpy(out + used, part, size);
        used += size;
        out[used] = 0;
        free(part);
    }
    free(out);
    return NULL;
}

uint8_t *x11_convert(X11 *x, Atom selection, Atom target, Time time, size_t *bytes) {
    Wanted wanted = {x, selection, target};
    const Atom property = ATOM(x, VIVID_SELECTION);
    XEvent e;
    Atom type;
    int format;
    size_t count;
    *bytes = 0;
    XDeleteProperty(x->display, x->helper, property);
    XConvertSelection(x->display, selection, target, property, x->helper, time);
    if (!await(x, answer, &wanted, &e) || e.xselection.property == None) return NULL;
    uint8_t *data = x11_property(x, x->helper, property, true, &type, &format, &count);
    if (type == ATOM(x, INCR)) {
        free(data);
        XFlush(x->display);
        return parts(x, &wanted, bytes);
    }
    *bytes = count * (format == 32 ? sizeof(long) : (size_t)format / 8);
    return data;
}

static uint8_t *widen(uint8_t *latin, size_t *bytes) {
    char *out = malloc(*bytes * 2 + 4);
    size_t used = 0;
    for (size_t i = 0; out && i < *bytes; ++i) used += vv_encode(latin[i], out + used);
    if (out) out[used] = 0;
    free(latin);
    *bytes = used;
    return (uint8_t *)out;
}

uint8_t *x11_receive(LinuxApp *app, const char *const *types, bool primary, size_t *bytes, unsigned *which) {
    X11 *x = x11(app);
    const Atom selection = primary ? XA_PRIMARY : ATOM(x, CLIPBOARD);
    if (XGetSelectionOwner(x->display, selection) == None) return NULL;
    const Time time = now(x);
    size_t size = 0;
    uint8_t *data = x11_convert(x, selection, ATOM(x, TARGETS), time, &size);
    const long *offered = (const long *)(const void *)data;
    const size_t count = data ? size / sizeof(long) : 0;
    Atom found = None;
    for (unsigned k = 0; !found && types[k]; ++k) {
        const Atom type = XInternAtom(x->display, types[k], True);
        if (which) *which = k;
        for (size_t i = 0; type && !found && i < count; ++i) if ((Atom)offered[i] == type) found = type;
    }
    free(data);
    data = found ? x11_convert(x, selection, found, time, bytes) : NULL;
    return data && found == XA_STRING ? widen(data, bytes) : data;
}
#else
typedef int vivid_x11_selection_unused;
#endif
