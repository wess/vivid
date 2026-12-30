#if defined(__linux__)
#include "grab.h"
#include "../../../capture/capture.h"

typedef struct X11Film {
    struct X11Film *next;
    X11 *x;
    VividCapture *capture;
    VvSignal wake;
    bool ending;
    Atom name;
    VividRect at;
    char server[];
} Film;

typedef struct { X11Picture whole, small, last; } Pictures;

static bool fit(X11Picture *p, unsigned w, unsigned h) {
    if (p->pixels && p->w == w && p->h == h) return true;
    free(p->pixels);
    *p = (X11Picture){malloc((size_t)w * h * 4), w, h};
    return p->pixels != NULL;
}

static void target(const VividCapture *c, unsigned w, unsigned h, unsigned *out_w, unsigned *out_h) {
    const unsigned most = c->options.width && c->options.width < VV_IMAGE_SIDE ? c->options.width :
        VV_IMAGE_SIDE;
    *out_w = w < most ? w : most;
    *out_h = (unsigned)((uint64_t)h * *out_w / w);
    if (*out_h > VV_IMAGE_SIDE) { *out_h = VV_IMAGE_SIDE; *out_w = (unsigned)((uint64_t)w * *out_h / h); }
    if (!*out_w) *out_w = 1;
    if (!*out_h) *out_h = 1;
}

static bool shoot(VividCapture *c, X11Grab *g, VividRect at, Pictures *p) {
    const unsigned w = (unsigned)at.w, h = (unsigned)at.h;
    unsigned wide, high;
    if (!w || !h || w > 65535 || h > 65535 || !fit(&p->whole, w, h)) return false;
    if (!x11_grab_read(g, (int)at.x, (int)at.y, &p->whole, !c->options.hide_cursor)) return false;
    target(c, w, h, &wide, &high);
    X11Picture *out = &p->whole;
    if (wide != w || high != h) {
        if (!fit(&p->small, wide, high)) return false;
        x11_picture_shrink(&p->small, &p->whole);
        out = &p->small;
    }
    const size_t bytes = (size_t)wide * high * 4;
    if (p->last.pixels && p->last.w == wide && p->last.h == high &&
            !memcmp(p->last.pixels, out->pixels, bytes)) return true;
    vv_capture_send(c, &(VividFrameData){.format = VV_PIXELS_BGRA, .width = wide, .height = high,
        .planes = {out->pixels}, .opaque = true});
    const X11Picture old = p->last;
    p->last = *out;
    *out = old;
    return true;
}

static bool rest(VividCapture *c, double until) {
    Film *f = c->native;
    vv_lock(&c->lock);
    for (double left; !c->stopped && !f->ending && (left = until - vv_now()) > 0;)
        vv_signal_wait(&f->wake, &c->lock, (unsigned)ceil(left * 1000));
    const bool go = !c->stopped && !f->ending;
    vv_unlock(&c->lock);
    return go;
}

static void enter(Film *f) {
    vv_lock(&f->x->films.lock);
    f->next = f->x->films.first;
    f->x->films.first = f;
    vv_unlock(&f->x->films.lock);
}

/* The host may go away right after this. */
static void leave(Film *f) {
    X11 *x = f->x;
    vv_lock(&x->films.lock);
    Film **at = &x->films.first;
    while (*at && *at != f) at = &(*at)->next;
    if (*at) *at = f->next;
    if (!x->films.first) vv_signal_all(&x->films.empty);
    vv_unlock(&x->films.lock);
}

static void end(Film *f) {
    vv_lock(&f->capture->lock);
    f->ending = true;
    vv_signal_all(&f->wake);
    vv_unlock(&f->capture->lock);
}

bool x11_films_close(X11 *x) {
    const double until = vv_now() + 3;
    vv_lock(&x->films.lock);
    for (Film *f = x->films.first; f; f = f->next) end(f);
    while (x->films.first && vv_now() < until) vv_signal_wait(&x->films.empty, &x->films.lock, 100);
    const bool ok = !x->films.first;
    vv_unlock(&x->films.lock);
    return ok;
}

static VV_THREAD film(void *data) {
    VividCapture *c = data;
    Film *f = c->native;
    Pictures p = {0};
    X11Grab *g = x11_grab_open(f->server);
    const double step = 1.0 / c->options.rate;
    bool running = false;
    if (!g) vv_capture_stage(c, VV_CAPTURE_FAILED, "Cannot connect to the display");
    double next = vv_now(), looked = next;
    while (g && rest(c, next)) {
        bool here = true;
        if (vv_now() >= looked + 1) {
            looked = vv_now();
            XSync(x11_grab_display(g), True);
            here = x11_monitor(x11_grab_display(g), 0, &f->name, &f->at);
        }
        if (!here || !shoot(c, g, f->at, &p)) {
            const bool again = here && !x11_grab_lost(g) && x11_monitor(x11_grab_display(g), 0, &f->name,
                &f->at) && shoot(c, g, f->at, &p);
            if (!again) {
                vv_capture_stage(c, running ? VV_CAPTURE_STOPPED : VV_CAPTURE_FAILED, "The display is gone");
                break;
            }
        }
        if (!running) vv_capture_stage(c, VV_CAPTURE_RUNNING, NULL);
        running = true;
        next = fmax(next + step, vv_now());
    }
    x11_grab_close(g);
    free(p.whole.pixels);
    free(p.small.pixels);
    free(p.last.pixels);
    vv_capture_stage(c, VV_CAPTURE_STOPPED, NULL);
    leave(f);
    vv_capture_drop(c);
    return VV_THREAD_END;
}

static bool start(void *host, VividCapture *c) {
    const LinuxApp *app = host;
    const char *server = app->link ? DisplayString(x11(app)->display) : NULL;
    Film *f = server ? calloc(1, sizeof(*f) + strlen(server) + 1) : NULL;
    if (!f) return false;
    memcpy(f->server, server, strlen(server) + 1);
    f->x = x11(app);
    f->capture = c;
    vv_signal_open(&f->wake);
    c->native = f;
    if (!x11_monitor(x11(app)->display, c->options.display, &f->name, &f->at)) return false;
    x11_grab_load();
    VvThread thread;
    vv_capture_keep(c);
    enter(f);
    if (vv_thread(&thread, film, c)) { pthread_detach(thread); return true; }
    leave(f);
    vv_capture_drop(c);
    return false;
}

static void stop(VividCapture *c) {
    Film *f = c->native;
    vv_lock(&c->lock);
    vv_signal_all(&f->wake);
    vv_unlock(&c->lock);
}

static const VvCaptureHost films = {.start = start, .stop = stop};

/* Under Wayland, the root window of the X server stays black. */
const VvCaptureHost *x11_capture(LinuxApp *app) {
    int opcode, event, error;
    X11 *x = x11(app);
    VividDisplay first;
    if (XQueryExtension(x->display, "XWAYLAND", &opcode, &event, &error)) return NULL;
    return x11_displays(app, &first, 1) && !strncmp(first.name, "XWAYLAND", 8) ? NULL : &films;
}
#else
typedef int vivid_x11_capture_unused;
#endif
