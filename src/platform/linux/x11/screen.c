#if defined(__linux__)
#include "x11.h"
#include "../library.h"

#include <X11/Xresource.h>

typedef struct {
    Atom name;
    Bool primary, automatic;
    int outputs, x, y, width, height, wide, high;
    unsigned long *list;
} Monitor;

static struct {
    Monitor *(*monitors)(Display *, Window, Bool, int *);
    void (*release)(Monitor *);
    void *(*info)(Display *, Window);
    short (*rate)(void *);
    void (*forget)(void *);
    Bool (*present)(Display *, int *, int *);
} randr;

static bool ready(Display *display) {
    static bool tried, found;
    const LinuxSymbol symbols[] = {
        {"XRRGetMonitors", &randr.monitors}, {"XRRFreeMonitors", &randr.release}, {"XRRGetScreenInfo",
        &randr.info}, {"XRRConfigCurrentRate", &randr.rate}, {"XRRFreeScreenConfigInfo", &randr.forget},
        {"XRRQueryVersion", &randr.present},
    };
    if (!tried) found = linux_library("libXrandr.so.2", symbols, sizeof(symbols) / sizeof(*symbols));
    tried = true;
    int major = 0, minor = 0;
    return found && randr.present(display, &major, &minor) && (major > 1 || minor >= 5);
}

float x11_scale(X11 *x) {
    Atom type;
    int format;
    size_t count;
    char *text = (char *)x11_property(x, x->root, XA_RESOURCE_MANAGER, false, &type, &format, &count);
    float dpi = 96;
    XrmInitialize();
    XrmDatabase all = text && format == 8 ? XrmGetStringDatabase(text) : NULL;
    XrmValue value = {0};
    char *kind = NULL;
    if (all && XrmGetResource(all, "Xft.dpi", "Xft.Dpi", &kind, &value) && value.addr)
        dpi = strtof(value.addr, NULL);
    if (all) XrmDestroyDatabase(all);
    free(text);
    return dpi >= 48 && dpi <= 768 ? dpi / 96 : 1;
}

static double interval(X11 *x) {
    void *info = ready(x->display) ? randr.info(x->display, x->root) : NULL;
    const short rate = info ? randr.rate(info) : 0;
    if (info) randr.forget(info);
    return 1.0 / (rate >= 20 && rate <= 1000 ? rate : 60);
}

static unsigned monitors(Display *display, VividRect *out, Atom *names,
                         unsigned capacity, unsigned *primary) {
    int count = 0;
    Monitor *all = ready(display) ? randr.monitors(display, DefaultRootWindow(display), True, &count) : NULL;
    unsigned used = 0;
    *primary = 0;
    for (int i = 0; all && i < count && used < capacity; ++i) {
        if (all[i].primary) *primary = used;
        names[used] = all[i].name;
        out[used++] = (VividRect){(float)all[i].x, (float)all[i].y,
            (float)all[i].width, (float)all[i].height};
    }
    if (all) randr.release(all);
    if (used) return used;
    names[0] = None;
    out[0] = (VividRect){0, 0, (float)DisplayWidth(display, DefaultScreen(display)),
        (float)DisplayHeight(display, DefaultScreen(display))};
    return 1;
}

void x11_screen(X11 *x) {
    VividRect all[16];
    Atom names[16];
    unsigned primary;
    monitors(x->display, all, names, 16, &primary);
    x->primary = all[primary];
    x->interval = interval(x);
}

bool x11_on_screen(X11 *x, VividRect r) {
    VividRect all[16];
    Atom names[16];
    unsigned primary;
    for (unsigned i = monitors(x->display, all, names, 16, &primary); i--;) {
        const VividRect seen = vv_intersect(all[i], r);
        if (seen.w > 80 && seen.h > 40) return true;
    }
    return false;
}

bool x11_monitor(Display *display, unsigned index, Atom *name, VividRect *pixels) {
    VividRect all[16];
    Atom names[16];
    unsigned primary;
    const unsigned count = monitors(display, all, names, 16, &primary);
    for (unsigned i = 0; i < count; ++i) {
        if (*name ? names[i] != *name : i != index) continue;
        *name = names[i];
        *pixels = all[i];
        return true;
    }
    return false;
}

size_t x11_displays(LinuxApp *app, VividDisplay *out, size_t capacity) {
    X11 *x = x11(app);
    VividRect all[16];
    Atom names[16];
    unsigned primary;
    const unsigned count = monitors(x->display, all, names, 16, &primary);
    long desktop = 0, areas[4 * 32];
    x11_values(x, x->root, ATOM(x, _NET_CURRENT_DESKTOP), &desktop, 1);
    const size_t have = x11_values(x, x->root, ATOM(x, _NET_WORKAREA), areas,
        sizeof(areas) / sizeof(*areas)) / 4;
    const long *area = desktop >= 0 && (size_t)desktop < have ? areas + 4 * desktop : have ? areas : NULL;
    const VividRect origin = all[primary];
    for (unsigned i = 0; i < count && i < capacity; ++i) {
        const VividRect b = all[i];
        VividRect work = area ? vv_intersect(b, (VividRect){(float)area[0], (float)area[1],
            (float)area[2], (float)area[3]}) : b;
        if (work.w < 1 || work.h < 1) work = b;
        const float s = x->scale;
        out[i] = (VividDisplay){
            .bounds = {(b.x - origin.x) / s, (b.y - origin.y) / s, b.w / s, b.h / s},
            .work = {(work.x - origin.x) / s, (work.y - origin.y) / s, work.w / s, work.h / s},
            .scale = s, .primary = i == primary};
        char *name = names[i] ? XGetAtomName(x->display, names[i]) : NULL;
        snprintf(out[i].name, sizeof(out[i].name), "%s", name ? name : "Display");
        vv_display_id(out[i].id, name ? name : "");
        if (name) XFree(name);
    }
    return count;
}

bool x11_window_display(const LinuxWindow *w, VividDisplay *out) {
    VividDisplay all[16];
    const size_t count = x11_displays(w->app, all, 16);
    float best = 0;
    for (size_t i = 0; i < count && i < 16; ++i) {
        const VividRect seen = vv_intersect(all[i].bounds, w->ui->shown.frame);
        if (seen.w <= 0 || seen.h <= 0 || seen.w * seen.h <= best) continue;
        best = seen.w * seen.h;
        *out = all[i];
    }
    return best > 0;
}

bool x11_find_display(X11 *x, const char *id, VividRect *pixels) {
    VividRect all[16];
    Atom names[16];
    unsigned primary;
    if (!id || !*id) return false;
    for (unsigned i = monitors(x->display, all, names, 16, &primary); i--;) {
        char *name = names[i] ? XGetAtomName(x->display, names[i]) : NULL, known[40];
        vv_display_id(known, name ? name : "");
        if (name) XFree(name);
        if (strcmp(known, id)) continue;
        *pixels = all[i];
        return true;
    }
    return false;
}
#else
typedef int vivid_x11_screen_unused;
#endif
