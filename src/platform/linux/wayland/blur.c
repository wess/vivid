#if defined(__linux__) && defined(VV_WAYLAND)
#include "wayland.h"

/* org_kde_kwin_blur, which wayland-protocols doesn't hold. */
extern const struct wl_interface wl_surface_interface, wl_region_interface;

enum { CREATE = 0, UNSET = 1 };
enum { COMMIT = 0, REGION = 1, RELEASE = 2 };

static const struct wl_interface blur_interface;
static const struct wl_interface *const create_types[] = {&blur_interface, &wl_surface_interface};
static const struct wl_interface *const region_types[] = {&wl_region_interface};
static const struct wl_message manager_requests[] = {
    {"create", "no", (const struct wl_interface **)create_types}, {"unset", "o",
    (const struct wl_interface **)create_types + 1},
};
static const struct wl_message blur_requests[] = {
    {"commit", "", NULL}, {"set_region", "?o", (const struct wl_interface **)region_types}, {"release", "",
    NULL},
};
const struct wl_interface way_blur_interface = {"org_kde_kwin_blur_manager", 1, 2, manager_requests, 0, NULL};
static const struct wl_interface blur_interface = {"org_kde_kwin_blur", 1, 3, blur_requests, 0, NULL};

static void ask(WayWindow *w, struct wl_region *region) {
    wl_proxy_marshal(w->blur, REGION, region);
    wl_proxy_marshal(w->blur, COMMIT);
}

void way_blur_drop(WayWindow *w) {
    if (!w->blur) return;
    wl_proxy_marshal(w->blur, RELEASE);
    wl_proxy_destroy(w->blur);
    w->blur = NULL;
}

void way_blur(WayWindow *w) {
    Way *x = way_of(w);
    const bool wanted = w->base.ui->app.backdrop == VV_BACKDROP_BLURRED && x->blurs;
    if (!wanted) {
        if (w->blur && x->blurs) wl_proxy_marshal(x->blurs, UNSET, w->surface);
        way_blur_drop(w);
        return;
    }
    if (!w->blur) w->blur = wl_proxy_marshal_constructor(x->blurs, CREATE, &blur_interface, NULL, w->surface);
    if (!w->blur) return;
    const VividRect r = way_window_inner(w);
    struct wl_region *region = r.w < w->w || r.h < w->h ? wl_compositor_create_region(x->compositor) : NULL;
    if (region) wl_region_add(region, (int)r.x, (int)r.y, (int)r.w, (int)r.h);
    ask(w, region);
    if (region) wl_region_destroy(region);
}
#else
typedef int vivid_wayland_blur_unused;
#endif
