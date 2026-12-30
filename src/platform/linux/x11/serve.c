#if defined(__linux__)
#include "x11.h"

static size_t part(X11 *x) {
    const size_t most = (size_t)XMaxRequestSize(x->display) * 4 - 256;
    return most < 200000 ? most : 200000;
}

static LinuxClip *narrow(const LinuxClip *c) {
    LinuxClip *out = linux_clip(c->data, c->bytes, NULL);
    size_t used = 0;
    if (!out) return NULL;
    for (const char *p = (const char *)c->data; *p;) {
        const uint32_t code = vv_utf8(&p);
        out->data[used++] = code < 256 ? (uint8_t)code : '?';
    }
    out->bytes = used;
    return out;
}

static bool give(X11 *x, Window to, Atom property, Atom target, LinuxClip *c) {
    if (c->bytes <= part(x)) {
        XChangeProperty(x->display, to, property, target, 8, PropModeReplace, c->data, (int)c->bytes);
        return true;
    }
    if (!vv_reserve((void **)&x->sends, &x->send_capacity, (size_t)x->send_count + 1, sizeof(*x->sends), 64))
        return false;
    const long bytes = (long)c->bytes;
    x->sends[x->send_count++] = (X11Send){to, property, target, linux_clip_hold(c), 0, vv_now() + 10};
    XSelectInput(x->display, to, PropertyChangeMask);
    XChangeProperty(x->display, to, property, ATOM(x, INCR), 32, PropModeReplace,
        (const unsigned char *)&bytes, 1);
    return true;
}

static bool answer(X11 *x, Window to, Atom property, Atom target, unsigned slot) {
    LinuxClip *c = x->clips[slot];
    const Atom text[] = {ATOM(x, TARGETS), ATOM(x, TIMESTAMP), ATOM(x, MULTIPLE), x->atoms[ATOM_TEXT_UTF8],
        ATOM(x, UTF8_STRING), x->atoms[ATOM_TEXT_PLAIN], ATOM(x, TEXT), XA_STRING, x->atoms[ATOM_HINT]};
    const Atom kind = c->type ? XInternAtom(x->display, c->type, False) : None;
    const Atom image[] = {ATOM(x, TARGETS), ATOM(x, TIMESTAMP), ATOM(x, MULTIPLE), kind};
    if (target == ATOM(x, TARGETS)) {
        XChangeProperty(x->display, to, property, XA_ATOM, 32, PropModeReplace,
                        (const unsigned char *)(c->type ? image : text), c->type ? 4 : c->secret ? 9 : 8);
        return true;
    }
    if (target == ATOM(x, TIMESTAMP)) {
        const long time = (long)x->owned[slot];
        XChangeProperty(x->display, to, property, XA_INTEGER, 32, PropModeReplace,
            (const unsigned char *)&time, 1);
        return true;
    }
    if (c->type) return target == kind && give(x, to, property, target, c);
    if (target == x->atoms[ATOM_HINT]) {
        if (c->secret)
            XChangeProperty(x->display, to, property, target, 8, PropModeReplace,
                (const unsigned char *)"secret", 6);
        return c->secret;
    }
    if (target == XA_STRING) {
        LinuxClip *latin = narrow(c);
        const bool ok = latin && give(x, to, property, target, latin);
        linux_clip_drop(latin);
        return ok;
    }
    for (unsigned i = 3; i < 7; ++i)
        if (target == text[i])
            return give(x, to, property, target == ATOM(x, TEXT) ? ATOM(x, UTF8_STRING) : target, c);
    return false;
}

static bool several(X11 *x, const XSelectionRequestEvent *r, unsigned slot) {
    long pairs[64];
    const size_t n = r->property ? x11_values(x, r->requestor, r->property, pairs, 64) & ~(size_t)1 : 0;
    for (size_t i = 0; i < n; i += 2) {
        const Atom target = (Atom)pairs[i], property = (Atom)pairs[i + 1];
        if (!property || target == ATOM(x, MULTIPLE) || !answer(x, r->requestor, property, target, slot))
            pairs[i + 1] = None;
    }
    if (n) XChangeProperty(x->display, r->requestor, r->property, ATOM(x, ATOM_PAIR), 32, PropModeReplace,
                           (const unsigned char *)pairs, (int)n);
    return n > 0;
}

static void requested(X11 *x, const XSelectionRequestEvent *r) {
    const unsigned slot = r->selection == XA_PRIMARY;
    const Atom property = r->property ? r->property : r->target;
    bool ok = (slot || r->selection == ATOM(x, CLIPBOARD)) && x->clips[slot];
    if (ok)
        ok = r->target == ATOM(x, MULTIPLE) ? several(x, r, slot) : answer(x, r->requestor,
            property, r->target, slot);
    XEvent e = {.xselection = {.type = SelectionNotify, .requestor = r->requestor, .selection = r->selection,
                               .target = r->target, .property = ok ? property : None, .time = r->time}};
    XSendEvent(x->display, r->requestor, False, NoEventMask, &e);
    XFlush(x->display);
}

static void finish(X11 *x, unsigned i) {
    const Window to = x->sends[i].to;
    linux_clip_drop(x->sends[i].clip);
    x->sends[i] = x->sends[--x->send_count];
    for (unsigned k = 0; k < x->send_count; ++k) if (x->sends[k].to == to) return;
    XSelectInput(x->display, to, NoEventMask);
}

static void taken(X11 *x, const XPropertyEvent *e) {
    for (unsigned i = 0; i < x->send_count; ++i) {
        X11Send *s = &x->sends[i];
        if (s->to != e->window || s->property != e->atom) continue;
        const size_t left = s->clip->bytes - s->at, most = part(x), n = left < most ? left : most;
        XChangeProperty(x->display, s->to, s->property, s->target, 8, PropModeReplace,
            s->clip->data + s->at, (int)n);
        XFlush(x->display);
        s->at += n;
        s->until = vv_now() + 10;
        if (!n) finish(x, i);
        return;
    }
}

void x11_serve(X11 *x, const XEvent *e) {
    if (e->type == SelectionRequest) requested(x, &e->xselectionrequest);
    if (e->type == PropertyNotify && e->xproperty.state == PropertyDelete) taken(x, &e->xproperty);
    if (e->type != SelectionClear) return;
    const unsigned slot = e->xselectionclear.selection == XA_PRIMARY;
    if (!slot && e->xselectionclear.selection != ATOM(x, CLIPBOARD)) return;
    if (XGetSelectionOwner(x->display, e->xselectionclear.selection) == x->helper) return;
    linux_clip_drop(x->clips[slot]);
    x->clips[slot] = NULL;
}

double x11_serve_tick(X11 *x, double now) {
    double next = INFINITY;
    for (unsigned i = 0; i < x->send_count;) {
        if (now >= x->sends[i].until) { finish(x, i); continue; }
        next = fmin(next, x->sends[i++].until);
    }
    return next;
}

void x11_serve_close(X11 *x) {
    while (x->send_count) finish(x, 0);
    free(x->sends);
}
#else
typedef int vivid_x11_serve_unused;
#endif
