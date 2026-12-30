#if defined(__linux__) && defined(VV_WAYLAND)
#include "wayland.h"

static void capabilities(void *data, struct wl_seat *seat, uint32_t all) {
    LinuxApp *app = data;
    Way *x = way(app);
    (void)seat;
    if (all & WL_SEAT_CAPABILITY_POINTER) way_pointer_open(app);
    else way_pointer_close(x);
    if (all & WL_SEAT_CAPABILITY_KEYBOARD) way_keyboard_open(app);
    else way_keyboard_close(app);
}

static void name(void *data, struct wl_seat *seat, const char *text) { (void)data; (void)seat; (void)text; }
static const struct wl_seat_listener listener = {.capabilities = capabilities, .name = name};

void way_seat_add(LinuxApp *app, uint32_t id, uint32_t version) {
    Way *x = way(app);
#if defined(WL_POINTER_AXIS_VALUE120_SINCE_VERSION)
    const uint32_t most = 8;
#else
    const uint32_t most = 5;
#endif
    x->seat_name = id;
    x->seat_version = version < most ? version : most;
    x->seat = wl_registry_bind(x->registry, id, &wl_seat_interface, x->seat_version);
    if (!x->seat) return;
    wl_seat_add_listener(x->seat, &listener, app);
    way_seat_devices(app);
}

void way_seat_devices(LinuxApp *app) {
    if (!way(app)->seat) return;
    way_data_open(app);
    way_text_open(app);
}

void way_seat_remove(LinuxApp *app) {
    Way *x = way(app);
    if (!x->seat) return;
    way_pointer_close(x);
    way_keyboard_close(app);
    way_text_close(x);
    way_data_close(app);
    if (x->seat_version >= WL_SEAT_RELEASE_SINCE_VERSION) wl_seat_release(x->seat);
    else wl_seat_destroy(x->seat);
    x->seat = NULL;
    x->serial = x->modifiers = 0;
}
#else
typedef int vivid_wayland_seat_unused;
#endif
