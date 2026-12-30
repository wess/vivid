#if defined(__linux__) && defined(VV_WAYLAND)
#include "wayland.h"

static float bar(const WayWindow *w) { return way_bar_shown(w) ? WAY_BAR : 0; }

static void update(WayWindow *w) {
    /* Wayland never tells a client where its windows are. */
    VividRect *saved = w->base.ui->app.restore;
    const VividPoint at = saved ? (VividPoint){saved->x, saved->y} : (VividPoint){0, 0};
    linux_state(&w->base, (VividWindowState){.frame = {0, 0, w->w, w->h}, .hidden = !w->shell,
        .maximized = w->now.maximized && !w->now.fullscreen, .fullscreen = w->now.fullscreen});
    if (saved) { saved->x = at.x; saved->y = at.y; }
}

VividRect way_window_inner(const WayWindow *w) {
    const float left = linux_shadow(&w->base, VV_EDGE_LEFT), top = linux_shadow(&w->base, VV_EDGE_TOP);
    const VividRect r = {left, top, w->w - left - linux_shadow(&w->base, VV_EDGE_RIGHT),
        w->h - top - linux_shadow(&w->base, VV_EDGE_BOTTOM)};
    return r.w >= 1 && r.h >= 1 ? r : (VividRect){0, 0, w->w, w->h};
}

static void reach(WayWindow *w, VividRect r) {
    const int more = 10;
    struct wl_region *region = r.w < w->w || r.h < w->h ? wl_compositor_create_region(way_of(w)->compositor) :
        NULL;
    if (region)
        wl_region_add(region, (int)r.x - more, (int)r.y - more, (int)r.w + 2 * more, (int)r.h + 2 * more);
    if (region || w->narrowed) wl_surface_set_input_region(w->surface, region);
    if (region) wl_region_destroy(region);
    w->narrowed = region != NULL;
}

static void way_window_fit(WayWindow *w) {
    const float top = bar(w);
    const VividRect r = way_window_inner(w);
    if (w->shell)
        xdg_surface_set_window_geometry(w->shell, (int)r.x, (int)(r.y - top), (int)r.w, (int)(r.h + top));
    reach(w, r);
    if (w->blur) way_blur(w);
    linux_resized(&w->base, (unsigned)fmaxf(1, roundf(w->w * w->base.scale)),
        (unsigned)fmaxf(1, roundf(w->h * w->base.scale)), w->base.scale);
    w->base.ui->dirty = true;
    update(w);
}

static void way_window_scale(WayWindow *w, float scale) {
    if (scale == w->base.scale || !(scale >= 0.25f && scale <= 16)) return;
    w->base.scale = scale;
    way_window_fit(w);
}

static void rescale(WayWindow *w) {
    if (!w->fraction) way_window_scale(w, (float)way_output_scale(way_of(w), w->entered));
}

static void touch(void *data, struct wl_output *output, bool inside) {
    WayWindow *w = data;
    const Way *x = way_of(w);
    for (unsigned i = 0; i < WAY_OUTPUTS; ++i) {
        if (!output || x->outputs[i].object != output) continue;
        w->entered = inside ? w->entered | UINT32_C(1) << i : w->entered & ~(UINT32_C(1) << i);
    }
    if (w->entered) rescale(w);
}

static void enter(void *data, struct wl_surface *s, struct wl_output *o) { (void)s; touch(data, o, true); }
static void leave(void *data, struct wl_surface *s, struct wl_output *o) { (void)s; touch(data, o, false); }
static const struct wl_surface_listener surface_listener = {.enter = enter, .leave = leave};

#if defined(VV_FRACTION)
static void preferred(void *data, struct wp_fractional_scale_v1 *f, uint32_t scale) {
    (void)f;
    way_window_scale(data, (float)scale / 120);
}

static const struct wp_fractional_scale_v1_listener fraction_listener = {.preferred_scale = preferred};
#endif

static void limits(WayWindow *w) {
    const VividApp *a = &w->base.ui->app;
    const VividSize own = {w->back_w, w->back_h}, least = a->fixed_size ? own : linux_least(a),
        most = a->fixed_size ? own : linux_most(a);
    const float top = way_bar_shown(w) || w->bar.surface ? WAY_BAR : 0,
        shadow = linux_own(&w->base) ? 2 * w->base.inset : 0;
    xdg_toplevel_set_min_size(w->top, (int)fmaxf(1, least.w - shadow), (int)fmaxf(1, least.h + top - shadow));
    xdg_toplevel_set_max_size(w->top, most.w > 0 ? (int)fmaxf(1, most.w - shadow) : 0,
        most.h > 0 ? (int)fmaxf(1, most.h + top - shadow) : 0);
}

static void decorate(WayWindow *w, bool server) {
    const bool own = linux_undecorated(&w->base.ui->app), wanted = !server && !own,
        had = w->bar.surface != NULL;
    if (server == w->base.framed && wanted == had) return;
    w->base.framed = server;
    if (had && !wanted) way_bar_close(w);
    if (wanted && !had && !way_bar_open(w)) return;
    if (own) w->base.grips = w->base.ui->app.frame == VV_FRAME_HIDDEN ? 15 : 0;
    else w->base.grips = server ? 0 : VV_EDGE_LEFT | VV_EDGE_RIGHT | VV_EDGE_BOTTOM;
    if (w->top) limits(w);
    if (w->configured) way_window_fit(w);
}

static void decided(void *data, struct zxdg_toplevel_decoration_v1 *d, uint32_t mode) {
    (void)d;
    decorate(data, mode == ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
}

static const struct zxdg_toplevel_decoration_v1_listener decoration_listener = {.configure = decided};

static void choose(WayWindow *w) {
    zxdg_toplevel_decoration_v1_set_mode(w->decoration,
        linux_undecorated(&w->base.ui->app) ? ZXDG_TOPLEVEL_DECORATION_V1_MODE_CLIENT_SIDE :
        ZXDG_TOPLEVEL_DECORATION_V1_MODE_SERVER_SIDE);
}

void way_window_decorate(LinuxWindow *window) {
    WayWindow *w = (WayWindow *)window;
    if (!w->top) return;
    if (w->decoration) choose(w);
    if (!w->decoration || w->bar.surface) decorate(w, window->framed);
    limits(w);
    way_window_fit(w);
}

void way_window_refit(LinuxWindow *window) {
    WayWindow *w = (WayWindow *)window;
    if (w->top) limits(w);
    way_window_fit(w);
}

static void configured(void *data, struct xdg_surface *shell, uint32_t serial) {
    WayWindow *w = data;
    xdg_surface_ack_configure(shell, serial);
    const bool sized = w->next.maximized || w->next.fullscreen || w->next.tiled;
    w->now = w->next;
    w->base.tiled = w->now.maximized || w->now.fullscreen ? 15 : w->now.tiled;
    float width = (float)w->next.w + linux_shadow(&w->base, VV_EDGE_LEFT) +
        linux_shadow(&w->base, VV_EDGE_RIGHT);
    float height = (float)w->next.h - bar(w) + linux_shadow(&w->base, VV_EDGE_TOP) +
        linux_shadow(&w->base, VV_EDGE_BOTTOM);
    if (w->next.w <= 0) width = sized ? w->w : w->back_w;
    if (w->next.h <= 0) height = sized ? w->h : w->back_h;
    w->next.w = w->next.h = 0; /* A change of the decoration alone comes without a size. */
    if (!sized) {
        const VividSize least = linux_least(&w->base.ui->app), most = linux_most(&w->base.ui->app);
        width = vv_clamp(width, w->base.ui->app.fixed_size ? 1 : least.w, most.w > 0 &&
            !w->base.ui->app.fixed_size ? most.w : 32767);
        height = vv_clamp(height, w->base.ui->app.fixed_size ? 1 : least.h, most.h > 0 &&
            !w->base.ui->app.fixed_size ? most.h : 32767);
        w->back_w = width;
        w->back_h = height;
    }
    w->w = vv_clamp(width, 1, 32767);
    w->h = vv_clamp(height, 1, 32767);
    w->configured = true;
    way_window_fit(w);
    linux_active(&w->base, w->now.active);
}

static const struct xdg_surface_listener shell_listener = {.configure = configured};

static void toplevel(void *data, struct xdg_toplevel *top, int32_t width, int32_t height,
                     struct wl_array *states) {
    WayWindow *w = data;
    (void)top;
    memset(&w->next, 0, sizeof(w->next));
    w->next.w = width;
    w->next.h = height;
    for (size_t i = 0; i < states->size / sizeof(uint32_t); ++i) {
        const uint32_t state = ((const uint32_t *)states->data)[i];
        w->next.maximized |= state == XDG_TOPLEVEL_STATE_MAXIMIZED;
        w->next.fullscreen |= state == XDG_TOPLEVEL_STATE_FULLSCREEN;
        w->next.active |= state == XDG_TOPLEVEL_STATE_ACTIVATED;
        w->next.tiled |= state == XDG_TOPLEVEL_STATE_TILED_LEFT ? (unsigned)VV_EDGE_LEFT :
                         state == XDG_TOPLEVEL_STATE_TILED_RIGHT ? (unsigned)VV_EDGE_RIGHT :
                         state == XDG_TOPLEVEL_STATE_TILED_TOP ? (unsigned)VV_EDGE_TOP :
                         state == XDG_TOPLEVEL_STATE_TILED_BOTTOM ? (unsigned)VV_EDGE_BOTTOM : 0;
#if defined(XDG_TOPLEVEL_STATE_SUSPENDED_SINCE_VERSION)
        w->next.suspended |= state == XDG_TOPLEVEL_STATE_SUSPENDED;
#endif
    }
}

static void closing(void *data, struct xdg_toplevel *top) { (void)top; linux_ask(data); }
#if defined(XDG_TOPLEVEL_CONFIGURE_BOUNDS_SINCE_VERSION)
static void bounds(void *data, struct xdg_toplevel *top, int32_t w, int32_t h) {
    (void)data;
    (void)top;
    (void)w;
    (void)h;
}
#endif
#if defined(XDG_TOPLEVEL_WM_CAPABILITIES_SINCE_VERSION)
static void able(void *data, struct xdg_toplevel *top, struct wl_array *all) {
    WayWindow *w = data;
    (void)top;
    w->base.lacks = LINUX_MENU | LINUX_MINIMIZE | LINUX_MAXIMIZE | LINUX_FULLSCREEN;
    for (size_t i = 0; i < all->size / sizeof(uint32_t); ++i) {
        const uint32_t can = ((const uint32_t *)all->data)[i];
        w->base.lacks &= ~(can == XDG_TOPLEVEL_WM_CAPABILITIES_WINDOW_MENU ? (unsigned)LINUX_MENU :
                           can == XDG_TOPLEVEL_WM_CAPABILITIES_MAXIMIZE ? (unsigned)LINUX_MAXIMIZE :
                           can == XDG_TOPLEVEL_WM_CAPABILITIES_FULLSCREEN ? (unsigned)LINUX_FULLSCREEN :
                           can == XDG_TOPLEVEL_WM_CAPABILITIES_MINIMIZE ? (unsigned)LINUX_MINIMIZE : 0);
    }
    w->base.ui->dirty = true;
    if (w->bar.ui) w->bar.ui->dirty = true;
}
#endif
static const struct xdg_toplevel_listener top_listener = {
    .configure = toplevel, .close = closing,
#if defined(XDG_TOPLEVEL_CONFIGURE_BOUNDS_SINCE_VERSION)
    .configure_bounds = bounds,
#endif
#if defined(XDG_TOPLEVEL_WM_CAPABILITIES_SINCE_VERSION)
    .wm_capabilities = able,
#endif
};

static char *fitting(const char *text) {
    char *out = text ? linux_clean(text) : NULL;
    size_t n = out ? strlen(out) : 0;
    if (n > 2000) for (n = 2000; n && ((unsigned char)out[n] & 0xc0) == 0x80;) n--;
    if (out) out[n] = 0;
    return out;
}

LinuxWindow *way_window_open(LinuxApp *app, Vivid *ui, LinuxWindow *parent) {
    Way *x = way(app);
    WayWindow *w = calloc(1, sizeof(*w));
    if (!w) return NULL;
    const VividApp *a = &ui->app;
    const VividRect *saved = a->restore;
    const bool keep = saved && saved->w >= 1 && saved->h >= 1 && !a->fixed_size;
    (void)parent;
    w->w = w->back_w = keep ? saved->w : a->width ? (float)a->width : 1024;
    w->h = w->back_h = keep ? saved->h : a->height ? (float)a->height : 720;
    w->base = (LinuxWindow){.app = app, .ui = ui, .scale = (float)way_output_scale(x, 0), .interval = 0.001,
                            .grips = a->frame == VV_FRAME_HIDDEN ? 15 : 0};
    w->title = fitting(a->title ? a->title : "Vivid");
    w->surface = wl_compositor_create_surface(x->compositor);
    if (!w->title || !w->surface) {
        if (w->surface) wl_surface_destroy(w->surface);
        free(w->title);
        free(w);
        return NULL;
    }
    wl_surface_add_listener(w->surface, &surface_listener, w);
    if (x->viewporter) w->viewport = wp_viewporter_get_viewport(x->viewporter, w->surface);
#if defined(VV_FRACTION)
    if (x->fractions && w->viewport)
        w->fraction = wp_fractional_scale_manager_v1_get_fractional_scale(x->fractions, w->surface);
    if (w->fraction) wp_fractional_scale_v1_add_listener(w->fraction, &fraction_listener, w);
#endif
    way_window_fit(w);
    way_blur(w);
    return &w->base;
}

void way_window_named(LinuxWindow *window) {
    const WayWindow *w = (const WayWindow *)window;
    char *id = w->top ? fitting(linux_id(window)) : NULL;
    if (w->top) xdg_toplevel_set_app_id(w->top, id ? id : w->title);
    free(id);
}

void way_window_show(LinuxWindow *window) {
    WayWindow *w = (WayWindow *)window;
    Way *x = way_of(w);
    const VividApp *a = &window->ui->app;
    if (w->shell) return;
    w->configured = false;
    w->shell = xdg_wm_base_get_xdg_surface(x->shell, w->surface);
    w->top = w->shell ? xdg_surface_get_toplevel(w->shell) : NULL;
    if (!w->top) { window->closed = true; return; }
    xdg_surface_add_listener(w->shell, &shell_listener, w);
    xdg_toplevel_add_listener(w->top, &top_listener, w);
    xdg_toplevel_set_title(w->top, w->title);
    way_window_named(window);
    const WayWindow *over = (WayWindow *)window->parent;
    if (over && over->top && a->kind != VV_WINDOW_NORMAL) xdg_toplevel_set_parent(w->top, over->top);
    if (x->decorations)
        w->decoration = zxdg_decoration_manager_v1_get_toplevel_decoration(x->decorations, w->top);
    if (w->decoration) {
        zxdg_toplevel_decoration_v1_add_listener(w->decoration, &decoration_listener, w);
        choose(w);
    } else decorate(w, false);
    limits(w);
    if (!window->drawn && a->maximized) xdg_toplevel_set_maximized(w->top);
    if (!window->drawn && a->fullscreen) xdg_toplevel_set_fullscreen(w->top, NULL);
    wl_surface_commit(w->surface);
    const char *token = getenv("XDG_ACTIVATION_TOKEN");
    if (token && strlen(token) <= 2000 && x->activation && !a->unfocused) {
        xdg_activation_v1_activate(x->activation, token, w->surface);
        unsetenv("XDG_ACTIVATION_TOKEN");
    }
    window->ui->dirty = true;
}

static void hide(WayWindow *w) {
    if (!w->shell) return;
    way_forget(w);
    way_bar_close(w);
    if (w->callback) wl_callback_destroy(w->callback);
    if (w->exported) zxdg_exported_v2_destroy(w->exported);
    if (w->queue) wl_event_queue_destroy(w->queue);
    if (w->decoration) zxdg_toplevel_decoration_v1_destroy(w->decoration);
    if (w->top) xdg_toplevel_destroy(w->top);
    xdg_surface_destroy(w->shell);
    free(w->handle);
    w->callback = NULL;
    w->exported = NULL;
    w->queue = NULL;
    w->handle = NULL;
    w->decoration = NULL;
    w->top = NULL;
    w->shell = NULL;
    w->configured = false;
    w->base.framed = false;
    wl_surface_attach(w->surface, NULL, 0, 0);
    wl_surface_commit(w->surface);
    w->base.gone = true;
    linux_active(&w->base, false);
}

void way_window_close(LinuxWindow *window) {
    WayWindow *w = (WayWindow *)window;
    hide(w);
    way_forget(w);
    if (w->token) xdg_activation_token_v1_destroy(w->token);
    way_blur_drop(w);
#if defined(VV_FRACTION)
    if (w->fraction) wp_fractional_scale_v1_destroy(w->fraction);
#endif
    if (w->viewport) wp_viewport_destroy(w->viewport);
    wl_surface_destroy(w->surface);
    wl_display_flush(way_of(w)->display);
    free(w->title);
    free(w);
}

bool way_window_visible(const LinuxWindow *window) {
    const WayWindow *w = (const WayWindow *)window;
    return w->shell && w->configured && !w->callback && !w->now.suspended;
}

bool way_window_away(const LinuxWindow *window) {
    const WayWindow *w = (const WayWindow *)window;
    return !w->shell || w->now.suspended;
}

static void shown(void *data, struct wl_callback *callback, uint32_t time) {
    WayWindow *w = data;
    (void)time;
    wl_callback_destroy(callback);
    w->callback = NULL;
}

static const struct wl_callback_listener frame_listener = {.done = shown};

void way_window_drawing(LinuxWindow *window) {
    WayWindow *w = (WayWindow *)window;
    if (w->viewport) wp_viewport_set_destination(w->viewport, (int)w->w, (int)w->h);
    else wl_surface_set_buffer_scale(w->surface, (int)window->scale);
    w->callback = wl_surface_frame(w->surface);
    if (w->callback) wl_callback_add_listener(w->callback, &frame_listener, w);
    w->asked = vv_now();
}

void way_window_drew(LinuxWindow *window, bool submitted) {
    WayWindow *w = (WayWindow *)window;
    if (submitted || !w->callback) return;
    wl_callback_destroy(w->callback);
    w->callback = NULL;
}

static void granted(void *data, struct xdg_activation_token_v1 *token, const char *text) {
    WayWindow *w = data;
    xdg_activation_v1_activate(way_of(w)->activation, text, w->surface);
    xdg_activation_token_v1_destroy(token);
    w->token = NULL;
}

static const struct xdg_activation_token_v1_listener token_listener = {.done = granted};

static void activate(WayWindow *w) {
    Way *x = way_of(w);
    const WayWindow *from = x->keys.focus ? x->keys.focus : x->pointer.over;
    if (!x->activation || w->token) return;
    w->token = xdg_activation_v1_get_activation_token(x->activation);
    if (!w->token) return;
    xdg_activation_token_v1_add_listener(w->token, &token_listener, w);
    if (x->seat && x->serial) xdg_activation_token_v1_set_serial(w->token, x->serial, x->seat);
    if (from) xdg_activation_token_v1_set_surface(w->token, from->surface);
    char *id = fitting(linux_id(&w->base));
    if (id) xdg_activation_token_v1_set_app_id(w->token, id);
    free(id);
    xdg_activation_token_v1_commit(w->token);
}

bool way_window_grip(LinuxWindow *window, unsigned edges) {
    WayWindow *w = (WayWindow *)window;
    Way *x = way_of(w);
    if (!w->top || !x->seat) return false;
    xdg_toplevel_resize(w->top, x->seat, x->pointer.button, edges);
    window->taken = true;
    return true;
}

bool way_window_menu(LinuxWindow *window, VividPoint at) {
    WayWindow *w = (WayWindow *)window;
    const Way *x = way_of(w);
    if (!w->top || !x->seat || !x->pointer.button || window->lacks & LINUX_MENU) return false;
    xdg_toplevel_show_window_menu(w->top, x->seat, x->pointer.button, (int)vv_clamp(at.x, -32767, 32767),
        (int)vv_clamp(at.y, -32767, 32767));
    window->taken = true;
    return true;
}

bool way_window_backdrop(LinuxWindow *window) {
    way_blur((WayWindow *)window);
    return true;
}

void way_window_native(const LinuxWindow *window, VividNative *out) {
    const WayWindow *w = (const WayWindow *)window;
    *out = (VividNative){.kind = VV_NATIVE_WAYLAND, .window = w->surface, .display = way_of(w)->display};
}

bool way_window_command(LinuxWindow *window, VividCommand command) {
    WayWindow *w = (WayWindow *)window;
    Way *x = way_of(w);
    const VividApp *a = &window->ui->app;
    if (command == VV_WINDOW_HIDE) { hide(w); update(w); return true; }
    if (command == VV_WINDOW_SHOW || command == VV_WINDOW_RAISE) {
        const bool hidden = !w->shell;
        if (hidden) way_window_show(window);
        activate(w);
        return hidden || x->activation;
    }
    if (!w->top) return false;
    switch (command) {
        case VV_WINDOW_MINIMIZE: xdg_toplevel_set_minimized(w->top); return true;
        case VV_WINDOW_ZOOM:
            if (a->fixed_size || a->kind == VV_WINDOW_POPUP) return false;
            if (w->now.maximized) xdg_toplevel_unset_maximized(w->top);
            else xdg_toplevel_set_maximized(w->top);
            return true;
        case VV_WINDOW_FULLSCREEN:
            if (w->now.fullscreen) xdg_toplevel_unset_fullscreen(w->top);
            else xdg_toplevel_set_fullscreen(w->top, NULL);
            return true;
        case VV_WINDOW_DRAG:
            if (!x->seat) return false;
            xdg_toplevel_move(w->top, x->seat, x->pointer.button);
            window->taken = true;
            return true;
        default: return false;
    }
}

bool way_window_frame(LinuxWindow *window, const VividRect *frame, bool move, bool resize) {
    WayWindow *w = (WayWindow *)window;
    if (!resize || w->now.maximized || w->now.fullscreen || w->now.tiled) return false;
    (void)move;
    w->w = w->back_w = vv_clamp(roundf(frame->w), 1, 32767);
    w->h = w->back_h = vv_clamp(roundf(frame->h), 1, 32767);
    if (w->top) limits(w);
    way_window_fit(w);
    return true;
}

void way_window_title(LinuxWindow *window, const char *title) {
    WayWindow *w = (WayWindow *)window;
    char *next = fitting(title);
    if (!next) return;
    free(w->title);
    w->title = next;
    if (w->top) xdg_toplevel_set_title(w->top, next);
    if (w->bar.ui) w->bar.ui->dirty = true;
}

static void exported(void *data, struct zxdg_exported_v2 *e, const char *handle) {
    WayWindow *w = data;
    const size_t n = strlen(handle) + sizeof("wayland:");
    (void)e;
    free(w->handle);
    w->handle = malloc(n);
    if (w->handle) snprintf(w->handle, n, "wayland:%s", handle);
}

static const struct zxdg_exported_v2_listener exported_listener = {.handle = exported};

char *way_window_handle(LinuxWindow *window) {
    WayWindow *w = (WayWindow *)window;
    Way *x = way_of(w);
    if (!w->handle && x->exporter && w->shell && !w->queue &&
            (w->queue = wl_display_create_queue(x->display))) {
        struct zxdg_exporter_v2 *own = wl_proxy_create_wrapper(x->exporter);
        if (own) {
            wl_proxy_set_queue((struct wl_proxy *)own, w->queue);
            w->exported = zxdg_exporter_v2_export_toplevel(own, w->surface);
            wl_proxy_wrapper_destroy(own);
        }
        if (w->exported) {
            zxdg_exported_v2_add_listener(w->exported, &exported_listener, w);
            wl_display_roundtrip_queue(x->display, w->queue);
        }
    }
    return w->handle ? vv_strdup(w->handle) : NULL;
}
#else
typedef int vivid_wayland_window_unused;
#endif
