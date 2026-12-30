#if defined(__linux__) && defined(VV_WAYLAND)
#include "wayland.h"

#include <errno.h>

WayWindow *way_find(const LinuxApp *app, const struct wl_surface *surface, bool *bar) {
    for (unsigned i = 0; surface && i < app->count; ++i) {
        WayWindow *w = (WayWindow *)app->windows[i];
        if (w->surface != surface && w->bar.surface != surface) continue;
        if (bar) *bar = w->bar.surface == surface;
        return w;
    }
    return NULL;
}

void way_forget(WayWindow *w) {
    Way *x = way_of(w);
    if (x->pointer.over == w) x->pointer.over = NULL;
    if (x->keys.focus == w) { x->keys.focus = NULL; x->keys.repeating = 0; }
    if (x->text.focus == w) x->text.focus = NULL;
    if (x->data.over == w) x->data.over = NULL;
}

static void ping(void *data, struct xdg_wm_base *shell, uint32_t serial) {
    (void)data;
    xdg_wm_base_pong(shell, serial);
}

static const struct xdg_wm_base_listener shell_listener = {.ping = ping};

static uint32_t least(uint32_t a, uint32_t b) { return a < b ? a : b; }

static void global(void *data, struct wl_registry *registry, uint32_t name,
                   const char *kind, uint32_t version) {
    LinuxApp *app = data;
    Way *x = way(app);
#define BIND(slot, interface, most) \
    if (!x->slot && !strcmp(kind, interface.name)) { \
        x->slot = wl_registry_bind(registry, name, &interface, \
            least(version, least(most, (uint32_t)interface.version))); \
        return; \
    }
    BIND(compositor, wl_compositor_interface, 4)
    BIND(subcompositor, wl_subcompositor_interface, 1)
    BIND(shm, wl_shm_interface, 1)
    BIND(viewporter, wp_viewporter_interface, 1)
    BIND(decorations, zxdg_decoration_manager_v1_interface, 1)
    BIND(outputs_manager, zxdg_output_manager_v1_interface, 2)
    BIND(exporter, zxdg_exporter_v2_interface, 1)
    BIND(activation, xdg_activation_v1_interface, 1)
    BIND(methods, zwp_text_input_manager_v3_interface, 1)
    BIND(copies, wl_data_device_manager_interface, 3)
    BIND(primaries, zwp_primary_selection_device_manager_v1_interface, 1)
    BIND(blurs, way_blur_interface, 1)
#if defined(VV_FRACTION)
    BIND(fractions, wp_fractional_scale_manager_v1_interface, 1)
#endif
#if defined(VV_SHAPE)
    BIND(shapes, wp_cursor_shape_manager_v1_interface, 1)
#endif
    if (!x->shell && !strcmp(kind, xdg_wm_base_interface.name)) {
        x->shell = wl_registry_bind(registry, name, &xdg_wm_base_interface,
            least(version, least(6, (uint32_t)xdg_wm_base_interface.version)));
        if (x->shell) xdg_wm_base_add_listener(x->shell, &shell_listener, app);
    } else if (!strcmp(kind, wl_output_interface.name)) way_output_add(x, name, version);
    else if (!x->seat && !strcmp(kind, wl_seat_interface.name)) way_seat_add(app, name, version);
}

static void removed(void *data, struct wl_registry *registry, uint32_t name) {
    LinuxApp *app = data;
    (void)registry;
    if (!way_output_remove(app, name) && way(app)->seat && way(app)->seat_name == name) way_seat_remove(app);
}

static const struct wl_registry_listener registry_listener = {.global = global, .global_remove = removed};

static void close_display(LinuxApp *app) {
    Way *x = app->link;
    if (!x) return;
    way_seat_remove(app);
    way_data_close(app);
    for (unsigned i = 0; i < WAY_OUTPUTS; ++i)
        if (x->outputs[i].object) way_output_remove(app, x->outputs[i].name);
#define DROP(slot, destroy) if (x->slot) destroy(x->slot)
    if (x->pointer.theme) wl_cursor_theme_destroy(x->pointer.theme);
    DROP(pointer.image, wl_surface_destroy);
    DROP(viewporter, wp_viewporter_destroy);
    DROP(decorations, zxdg_decoration_manager_v1_destroy);
    DROP(outputs_manager, zxdg_output_manager_v1_destroy);
    DROP(exporter, zxdg_exporter_v2_destroy);
    DROP(activation, xdg_activation_v1_destroy);
    DROP(methods, zwp_text_input_manager_v3_destroy);
    DROP(copies, wl_data_device_manager_destroy);
    DROP(primaries, zwp_primary_selection_device_manager_v1_destroy);
    DROP(blurs, wl_proxy_destroy);
#if defined(VV_FRACTION)
    DROP(fractions, wp_fractional_scale_manager_v1_destroy);
#endif
#if defined(VV_SHAPE)
    DROP(shapes, wp_cursor_shape_manager_v1_destroy);
#endif
    DROP(shell, xdg_wm_base_destroy);
    DROP(shm, wl_shm_destroy);
    DROP(subcompositor, wl_subcompositor_destroy);
    DROP(compositor, wl_compositor_destroy);
    DROP(registry, wl_registry_destroy);
    wl_display_flush(x->display);
    wl_display_disconnect(x->display);
    free(x);
    app->link = NULL;
}

static bool open_display(LinuxApp *app) {
    struct wl_display *display = wl_display_connect(NULL);
    Way *x = display ? calloc(1, sizeof(*x)) : NULL;
    if (!x) {
        if (display) wl_display_disconnect(display);
        return false;
    }
    app->link = x;
    x->display = display;
    x->registry = wl_display_get_registry(display);
    if (x->registry) wl_registry_add_listener(x->registry, &registry_listener, app);
    bool ok = x->registry && wl_display_roundtrip(display) >= 0 && x->compositor && x->shell;
    if (ok) {
        way_output_logical(x);
        way_seat_devices(app);
        ok = wl_display_roundtrip(display) >= 0;
    }
    if (!ok) close_display(app);
    return ok;
}

static bool prepare(LinuxApp *app, struct pollfd *poll) {
    Way *x = way(app);
    bool idle = true;
    *poll = (struct pollfd){.fd = wl_display_get_fd(x->display), .events = POLLIN};
    while (wl_display_prepare_read(x->display)) {
        idle = false;
        if (wl_display_dispatch_pending(x->display) >= 0) continue;
        poll->fd = -1;
        return false;
    }
    if (wl_display_flush(x->display) < 0 && errno == EAGAIN) poll->events |= POLLOUT;
    return idle;
}

static bool dispatch(LinuxApp *app, short events) {
    Way *x = way(app);
    if (wl_display_get_error(x->display)) return false;
    if (events & (POLLIN | POLLERR | POLLHUP)) {
        if (wl_display_read_events(x->display) < 0) return false;
    } else wl_display_cancel_read(x->display);
    return wl_display_dispatch_pending(x->display) >= 0;
}

static double tick(LinuxApp *app, double now) {
    double next = way_keyboard_tick(app, now);
    for (unsigned i = 0; i < app->count; ++i) {
        WayWindow *w = (WayWindow *)app->windows[i];
        if (w->base.closed) continue;
        if (w->bar.surface) {
            vivid_poll(w->bar.ui, now);
            way_bar_draw(w);
            next = fmin(next, vivid_deadline(w->bar.ui));
        }
        /* A counted run must end, even when no output shows the window. */
        if (!app->limit || !w->callback) continue;
        if (now >= w->asked + 1) { wl_callback_destroy(w->callback); w->callback = NULL; }
        else next = fmin(next, w->asked + 1);
    }
    return next;
}

static VkResult surface(VkInstance instance, void *window, VkSurfaceKHR *out) {
    const WayWindow *w = window;
    const VkWaylandSurfaceCreateInfoKHR info = {.sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR,
                                               .display = way_of(w)->display, .surface = w->surface};
    return vkCreateWaylandSurfaceKHR(instance, &info, NULL, out);
}

static LinuxWindow *focus(LinuxApp *app) { return way(app)->keys.focus ? &way(app)->keys.focus->base : NULL; }

const LinuxBackend linux_wayland = {
    .extension = VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME, .surface = surface, .paced = true,
    .open = open_display, .close = close_display, .prepare = prepare, .dispatch = dispatch, .tick = tick,
    .window_open = way_window_open, .window_show = way_window_show, .window_close = way_window_close,
    .visible = way_window_visible, .away = way_window_away, .drawing = way_window_drawing,
    .drew = way_window_drew, .command = way_window_command, .grip = way_window_grip,
    .frame = way_window_frame, .title = way_window_title, .displays = way_displays, .cursor = way_cursor,
    .caret = way_text_caret, .offer = way_offer, .offered = way_offered, .receive = way_receive,
    .handle = way_window_handle, .decorate = way_window_decorate, .refit = way_window_refit,
    .menu = way_window_menu, .backdrop = way_window_backdrop, .native = way_window_native,
    .named = way_window_named, .focus = focus, .display = way_window_display,
    .keyboard = way_keyboard, .key_at = way_key_at,
};
#else
typedef int vivid_wayland_app_unused;
#endif
