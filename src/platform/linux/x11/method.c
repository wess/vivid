#if defined(__linux__)
#include "x11.h"

#include <langinfo.h>
#include <locale.h>

void x11_method_busy(X11 *x) { x->quiet = vv_now() + 0.05; }

static void hold(const X11 *x) {
    const double left = x->quiet - vv_now();
    if (left > 0) vv_sleep((unsigned)(left * 1000) + 1);
}

static void compose(X11Window *w, unsigned caret) {
    x11_method_busy(x11_of(w));
    char *text = malloc((size_t)w->preedit_count * 4 + 1);
    size_t used = 0, at = 0;
    if (!text) return;
    for (unsigned i = 0; i < w->preedit_count; ++i) {
        if (i == caret) at = used;
        used += vv_encode(w->preedit[i], text + used);
    }
    if (caret >= w->preedit_count) at = used;
    text[used] = 0;
    Vivid *ui = linux_live(&w->base);
    /* What the editor kept must not come back before the input method has heard of it. */
    if (ui && (!w->composing || linux_marking(ui)))
        w->composing = vivid_compose(ui, text, at, at) && linux_marking(ui);
    free(text);
}

static void forget(X11Window *w) {
    w->composing = w->pending = w->pressed = false;
    w->preedit_count = 0;
    char *rest = Xutf8ResetIC(w->ic);
    if (rest) XFree(rest);
}

static void place(X11Window *w) {
    const VividRect r = w->placed = w->caret;
    XPoint spot = {(short)(r.x * w->base.scale), (short)((r.y + r.h) * w->base.scale)};
    XVaNestedList preedit = XVaCreateNestedList(0, XNSpotLocation, &spot, NULL);
    if (!preedit) return;
    XSetICValues(w->ic, XNPreeditAttributes, preedit, NULL);
    XFree(preedit);
}

static bool over(const X11Window *w) { return (w->composing || w->pressed) && !linux_marking(w->base.ui); }
/* Without a caret, letters are shortcuts and the input method must not take them. */
static bool wanted(const X11Window *w) { return w->editing && w->base.ui->shown.active; }
static bool moved(const X11Window *w) { return wanted(w) && memcmp(&w->caret, &w->placed, sizeof(w->caret)); }

static bool behind(const X11Window *w) {
    return w->ic && !w->base.closed && (over(w) || wanted(w) != w->focused || moved(w));
}

static double advance(X11Window *w) {
    X11 *x = x11_of(w);
    if (!behind(w)) return INFINITY;
    if (vv_now() < x->quiet) return x->quiet;
    if (over(w)) forget(w);
    else if (wanted(w) != w->focused) {
        w->focused = !w->focused;
        if (w->focused) XSetICFocus(w->ic);
        else XUnsetICFocus(w->ic);
    } else place(w);
    x11_method_busy(x);
    return behind(w) ? x->quiet : INFINITY;
}

double x11_method_tick(LinuxApp *app) {
    double next = INFINITY;
    for (unsigned i = 0; i < app->count; ++i) next = fmin(next, advance((X11Window *)app->windows[i]));
    return next;
}

bool x11_method_commit(X11Window *w) {
    x11_method_busy(x11_of(w));
    const bool kept = w->composing && !linux_marking(w->base.ui);
    if (!kept) w->composing = false;
    return !kept;
}

void x11_method_settle(X11Window *w, bool pressed) {
    if (pressed && w->pending && !linux_marking(w->base.ui)) w->pressed = true;
    advance(w);
}

static int start(XIC ic, XPointer data, XPointer nothing) {
    (void)ic; (void)nothing;
    ((X11Window *)(void *)data)->preedit_count = 0;
    return -1;
}

static void done(XIC ic, XPointer data, XPointer nothing) {
    X11Window *w = (X11Window *)(void *)data;
    (void)ic; (void)nothing;
    if (!w->preedit_count) return;
    w->preedit_count = 0;
    compose(w, 0);
}

static void draw(XIC ic, XPointer data, XIMPreeditDrawCallbackStruct *d) {
    X11Window *w = (X11Window *)(void *)data;
    (void)ic;
    const unsigned first = d->chg_first < 0 ? 0 : (unsigned)d->chg_first < w->preedit_count ?
        (unsigned)d->chg_first : w->preedit_count;
    const unsigned most = w->preedit_count - first, gone = d->chg_length < 0 ? 0 : (unsigned)d->chg_length <
        most ? (unsigned)d->chg_length : most;
    const XIMText *t = d->text;
    if (t && !(t->encoding_is_wchar ? (const void *)t->string.wide_char : (const void *)t->string.multi_byte))
        return;
    const unsigned added = t ? t->length : 0;
    if (!vv_reserve((void **)&w->preedit, &w->preedit_capacity, (size_t)w->preedit_count - gone + added,
            sizeof(*w->preedit), 65536)) return;
    memmove(w->preedit + first + added, w->preedit + first + gone, (most - gone) * sizeof(*w->preedit));
    const char *p = t && !t->encoding_is_wchar ? t->string.multi_byte : NULL;
    for (unsigned i = 0; i < added; ++i)
        w->preedit[first + i] = !p ? (uint32_t)t->string.wide_char[i] : *p ? vv_utf8(&p) : ' ';
    w->preedit_count += added - gone;
    compose(w, d->caret < 0 ? 0 : (unsigned)d->caret);
}

static void caret(XIC ic, XPointer data, XIMPreeditCaretCallbackStruct *c) {
    (void)ic;
    if (c->direction == XIMAbsolutePosition)
        compose((X11Window *)(void *)data, c->position < 0 ? 0 : (unsigned)c->position);
}

static XIMStyle choose(XIM im) {
    static const XIMStyle wanted[] = {XIMPreeditCallbacks | XIMStatusNothing,
        XIMPreeditPosition | XIMStatusNothing, XIMPreeditNothing | XIMStatusNothing,
        XIMPreeditNone | XIMStatusNone};
    XIMStyles *all = NULL;
    XIMStyle best = 0;
    if (XGetIMValues(im, XNQueryInputStyle, &all, NULL) || !all) return 0;
    for (size_t i = 0; !best && i < sizeof(wanted) / sizeof(*wanted); ++i)
        for (unsigned short j = 0; !best && j < all->count_styles; ++j)
            if (all->supported_styles[j] == wanted[i]) best = wanted[i];
    XFree(all);
    return best;
}

static void begin(LinuxApp *app);

static void destroyed(XIM im, XPointer data, XPointer nothing) {
    LinuxApp *app = (LinuxApp *)(void *)data;
    (void)im; (void)nothing;
    x11(app)->im = NULL;
    for (unsigned i = 0; i < app->count; ++i) {
        X11Window *w = (X11Window *)app->windows[i];
        w->ic = NULL;
        w->focused = false;
        done(NULL, (XPointer)w, NULL);
    }
    begin(app);
}

static bool open_method(LinuxApp *app, const char *modifiers) {
    X11 *x = x11(app);
    XSetLocaleModifiers(modifiers);
    XIM im = XOpenIM(x->display, NULL, NULL, NULL);
    if (!im) return false;
    for (unsigned i = 0; i < app->count; ++i) {
        X11Window *w = (X11Window *)app->windows[i];
        x11_method_drop(w);
    }
    if (x->im) { hold(x); XCloseIM(x->im); }
    x->im = im;
    x->style = choose(im);
    XIMCallback gone = {(XPointer)app, destroyed};
    XSetIMValues(im, XNDestroyCallback, &gone, NULL);
    for (unsigned i = 0; i < app->count; ++i) x11_method_window((X11Window *)app->windows[i]);
    return true;
}

static void arrived(Display *display, XPointer data, XPointer nothing) {
    (void)nothing;
    if (open_method((LinuxApp *)(void *)data, ""))
        XUnregisterIMInstantiateCallback(display, NULL, NULL, NULL, arrived, data);
}

static void begin(LinuxApp *app) {
    if (open_method(app, "")) return;
    XRegisterIMInstantiateCallback(x11(app)->display, NULL, NULL, NULL, arrived, (XPointer)app);
    if (!x11(app)->im) open_method(app, "@im=none");
}

void x11_method_open(LinuxApp *app) {
    setlocale(LC_CTYPE, "");
    if (strcmp(nl_langinfo(CODESET), "UTF-8") || !XSupportsLocale()) setlocale(LC_CTYPE, "C.UTF-8");
    begin(app);
}

void x11_method_close(X11 *x) {
    if (x->im) { hold(x); XCloseIM(x->im); }
    x->im = NULL;
}

void x11_method_drop(X11Window *w) {
    X11 *x = x11_of(w);
    if (!w->ic) return;
    hold(x);
    XDestroyIC(w->ic);
    if (w->focused) x11_method_busy(x);
    w->ic = NULL;
    w->focused = w->composing = w->pending = w->pressed = false;
}

void x11_method_window(X11Window *w) {
    X11 *x = x11_of(w);
    if (!x->im || !x->style || w->ic) return;
    hold(x);
    XVaNestedList preedit = NULL;
    XPoint spot = {0, 0};
    XIMCallback on_start = {(XPointer)w, (XIMProc)(void (*)(void))start},
        on_done = {(XPointer)w, (XIMProc)done};
    XIMCallback on_draw = {(XPointer)w, (XIMProc)(void (*)(void))draw}, on_caret = {(XPointer)w,
        (XIMProc)(void (*)(void))caret};
    if (x->style & XIMPreeditCallbacks)
        preedit = XVaCreateNestedList(0, XNSpotLocation, &spot, XNPreeditStartCallback, &on_start,
            XNPreeditDoneCallback, &on_done, XNPreeditDrawCallback, &on_draw,
            XNPreeditCaretCallback, &on_caret, NULL);
    else if (x->style & XIMPreeditPosition) preedit = XVaCreateNestedList(0, XNSpotLocation, &spot, NULL);
    w->ic = preedit ? XCreateIC(x->im, XNInputStyle, x->style, XNClientWindow, w->handle, XNFocusWindow,
        w->handle, XNPreeditAttributes, preedit, NULL) : NULL;
    if (!w->ic)
        w->ic = XCreateIC(x->im, XNInputStyle, x->style, XNClientWindow, w->handle,
            XNFocusWindow, w->handle, NULL);
    if (!w->ic)
        w->ic = XCreateIC(x->im, XNInputStyle, XIMPreeditNothing | XIMStatusNothing,
            XNClientWindow, w->handle, NULL);
    if (preedit) XFree(preedit);
    long events = 0;
    XWindowAttributes a;
    if (w->ic && !XGetICValues(w->ic, XNFilterEvents, &events, NULL) &&
        XGetWindowAttributes(x->display, w->handle, &a))
        XSelectInput(x->display, w->handle, a.your_event_mask | events);
    w->placed = (VividRect){0};
    x11_method_busy(x);
}

void x11_method_caret(LinuxWindow *window, bool active, VividRect r) {
    X11Window *w = (X11Window *)window;
    w->editing = active;
    if (active) w->caret = r;
    if (isfinite(advance(w))) linux_wake(window->app);
}
#else
typedef int vivid_x11_method_unused;
#endif
