#if defined(__linux__) && defined(VV_WAYLAND)
#define VK_USE_PLATFORM_WAYLAND_KHR
#include "../gpu/vulkan.h"

#include <errno.h>
#include <linux/input-event-codes.h>
#include <locale.h>
#include <poll.h>
#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client.h>
#include <wayland-cursor.h>
#include <xkbcommon/xkbcommon.h>
#include <xkbcommon/xkbcommon-compose.h>

#include "xdg.h"
#include "xdg.inc"

typedef struct {
    struct wl_output *object;
    uint32_t name;
    int scale;
    bool entered;
} Output;

typedef struct {
    Vivid *ui;
    struct wl_display *display;
    struct wl_registry *registry;
    struct wl_compositor *compositor;
    struct wl_surface *surface, *cursor_surface;
    struct wl_shm *shm;
    struct wl_cursor_theme *cursor_theme;
    struct wl_seat *seat;
    struct wl_pointer *pointer;
    struct wl_keyboard *keyboard;
    struct xdg_wm_base *wm;
    struct xdg_surface *shell;
    struct xdg_toplevel *toplevel;
    struct xkb_context *xkb;
    struct xkb_state *keys;
    struct xkb_compose_state *compose;
    Output outputs[16];
    unsigned w, h, scale;
    int repeat_rate, repeat_delay;
    uint32_t repeating_key, pointer_serial;
    double next_repeat;
    float x, y;
    bool configured, done;
} Wayland;

static VkResult make_surface(VkInstance instance, void *host, VkSurfaceKHR *surface) {
    Wayland *w = host;
    const VkWaylandSurfaceCreateInfoKHR info = {.sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR,
                                               .display = w->display, .surface = w->surface};
    return vkCreateWaylandSurfaceKHR(instance, &info, NULL, surface);
}

static void show_cursor(Wayland *w) {
    if (!w->pointer_serial || !w->pointer || !w->cursor_theme || !w->cursor_surface) return;
    struct wl_cursor *cursor = wl_cursor_theme_get_cursor(w->cursor_theme, "left_ptr");
    if (!cursor || !cursor->image_count) return;
    struct wl_cursor_image *image = cursor->images[0];
    struct wl_buffer *buffer = wl_cursor_image_get_buffer(image);
    if (!buffer) return;
    wl_pointer_set_cursor(w->pointer, w->pointer_serial, w->cursor_surface,
                          (int)image->hotspot_x, (int)image->hotspot_y);
    wl_surface_attach(w->cursor_surface, buffer, 0, 0);
    wl_surface_damage(w->cursor_surface, 0, 0, (int)image->width, (int)image->height);
    wl_surface_commit(w->cursor_surface);
}

static void choose_scale(Wayland *w) {
    unsigned scale = 1;
    for (unsigned i = 0; i < sizeof(w->outputs) / sizeof(*w->outputs); ++i)
        if (w->outputs[i].entered && w->outputs[i].scale > (int)scale)
            scale = (unsigned)w->outputs[i].scale;
    if (scale != w->scale) {
        w->scale = scale;
        wl_surface_set_buffer_scale(w->surface, (int)scale);
        w->ui->dirty = true;
    }
}

static void output_scale(void *data, struct wl_output *object, int32_t scale) {
    Wayland *w = data;
    for (unsigned i = 0; i < sizeof(w->outputs) / sizeof(*w->outputs); ++i)
        if (w->outputs[i].object == object && scale >= 1 && scale <= 8) w->outputs[i].scale = scale;
    if (w->surface) choose_scale(w);
}

static void output_geometry(void *data, struct wl_output *obj, int32_t x, int32_t y, int32_t w, int32_t h,
                            int32_t subpixel, const char *make, const char *model, int32_t transform) {
    (void)data; (void)obj; (void)x; (void)y; (void)w; (void)h;
    (void)subpixel; (void)make; (void)model; (void)transform;
}
static void output_mode(void *data, struct wl_output *obj, uint32_t flags,
                        int32_t w, int32_t h, int32_t refresh) {
    (void)data; (void)obj; (void)flags; (void)w; (void)h; (void)refresh;
}
static void output_done(void *data, struct wl_output *obj) { (void)data; (void)obj; }

static const struct wl_output_listener outputs = {
    .geometry = output_geometry, .mode = output_mode, .done = output_done, .scale = output_scale
};

static void surface_enter(void *data, struct wl_surface *surface, struct wl_output *obj) {
    Wayland *w = data;
    (void)surface;
    for (unsigned i = 0; i < sizeof(w->outputs) / sizeof(*w->outputs); ++i)
        if (w->outputs[i].object == obj) w->outputs[i].entered = true;
    choose_scale(w);
}
static void surface_leave(void *data, struct wl_surface *surface, struct wl_output *obj) {
    Wayland *w = data;
    (void)surface;
    for (unsigned i = 0; i < sizeof(w->outputs) / sizeof(*w->outputs); ++i)
        if (w->outputs[i].object == obj) w->outputs[i].entered = false;
    choose_scale(w);
}
static const struct wl_surface_listener surface_listener = {.enter = surface_enter, .leave = surface_leave};

static void mouse_motion(void *data, struct wl_pointer *pointer, uint32_t time, wl_fixed_t x, wl_fixed_t y) {
    Wayland *w = data;
    (void)pointer; (void)time;
    w->x = (float)wl_fixed_to_double(x); w->y = (float)wl_fixed_to_double(y);
    vivid_pointer(w->ui, w->x, w->y, -1);
}
static void mouse_enter(void *data, struct wl_pointer *pointer, uint32_t serial,
                        struct wl_surface *surface, wl_fixed_t x, wl_fixed_t y) {
    (void)surface;
    Wayland *w = data;
    w->pointer_serial = serial;
    show_cursor(w);
    mouse_motion(data, pointer, serial, x, y);
}
static void mouse_leave(void *data, struct wl_pointer *pointer, uint32_t serial, struct wl_surface *surface) {
    Wayland *w = data;
    (void)pointer; (void)serial; (void)surface;
    w->pointer_serial = 0;
    w->ui->capture = 0;
    vivid_pointer(w->ui, -1, -1, -1);
}
static void mouse_button(void *data, struct wl_pointer *pointer, uint32_t serial, uint32_t time,
                         uint32_t button, uint32_t state) {
    Wayland *w = data;
    (void)pointer; (void)serial; (void)time;
    if (button == BTN_LEFT)
        vivid_pointer(w->ui, w->x, w->y, state == WL_POINTER_BUTTON_STATE_PRESSED ? 1 : 0);
}
static void mouse_axis(void *data, struct wl_pointer *pointer, uint32_t time, uint32_t axis, wl_fixed_t value) {
    Wayland *w = data;
    (void)pointer; (void)time;
    if (axis == WL_POINTER_AXIS_VERTICAL_SCROLL)
        vivid_wheel(w->ui, w->x, w->y, (float)wl_fixed_to_double(value) * 2);
}
static void mouse_frame(void *data, struct wl_pointer *pointer) { (void)data; (void)pointer; }
static void axis_source(void *data, struct wl_pointer *pointer, uint32_t source) {
    (void)data; (void)pointer; (void)source;
}
static void axis_stop(void *data, struct wl_pointer *pointer, uint32_t time, uint32_t axis) {
    (void)data; (void)pointer; (void)time; (void)axis;
}
static void axis_discrete(void *data, struct wl_pointer *pointer, uint32_t axis, int32_t steps) {
    (void)data; (void)pointer; (void)axis; (void)steps;
}
static const struct wl_pointer_listener mouse = {
    .enter = mouse_enter, .leave = mouse_leave, .motion = mouse_motion, .button = mouse_button,
    .axis = mouse_axis, .frame = mouse_frame, .axis_source = axis_source,
    .axis_stop = axis_stop, .axis_discrete = axis_discrete
};

static VividKeyboardKey key_for(xkb_keysym_t symbol) {
    switch (symbol) {
        case XKB_KEY_Tab: case XKB_KEY_ISO_Left_Tab: return VV_TAB;
        case XKB_KEY_Return: case XKB_KEY_KP_Enter: return VV_ENTER;
        case XKB_KEY_space: return VV_SPACE;
        case XKB_KEY_Escape: return VV_ESCAPE;
        case XKB_KEY_BackSpace: return VV_BACKSPACE;
        case XKB_KEY_Delete: return VV_DELETE;
        case XKB_KEY_Left: return VV_LEFT;
        case XKB_KEY_Right: return VV_RIGHT;
        case XKB_KEY_Up: return VV_UP;
        case XKB_KEY_Down: return VV_DOWN;
        case XKB_KEY_Home: return VV_HOME;
        case XKB_KEY_End: return VV_END;
        default: return 0;
    }
}
static bool modifier(Wayland *w, const char *name) {
    return xkb_state_mod_name_is_active(w->keys, name, XKB_STATE_MODS_EFFECTIVE) > 0;
}
static void send_key(Wayland *w, uint32_t keycode) {
    if (!w->keys) return;
    const xkb_keysym_t symbol = xkb_state_key_get_one_sym(w->keys, keycode);
    const unsigned mods = (modifier(w, XKB_MOD_NAME_SHIFT) ? VV_SHIFT : 0) |
                          (modifier(w, XKB_MOD_NAME_CTRL) ? VV_CONTROL : 0) |
                          (modifier(w, XKB_MOD_NAME_ALT) ? VV_ALT : 0) |
                          (modifier(w, XKB_MOD_NAME_LOGO) ? VV_SUPER : 0);
    const VividKeyboardKey k = key_for(symbol);
    if (k && vivid_keyboard(w->ui, k, mods)) return;
    if (mods & (VV_CONTROL | VV_SUPER)) return;
    char text[64];
    int n = 0;
    if (w->compose && xkb_compose_state_feed(w->compose, symbol) == XKB_COMPOSE_FEED_ACCEPTED) {
        const enum xkb_compose_status status = xkb_compose_state_get_status(w->compose);
        if (status == XKB_COMPOSE_COMPOSING) return;
        if (status == XKB_COMPOSE_COMPOSED) n = xkb_compose_state_get_utf8(w->compose, text, sizeof(text));
        if (status != XKB_COMPOSE_NOTHING) xkb_compose_state_reset(w->compose);
        if (status == XKB_COMPOSE_CANCELLED) return;
    }
    if (!n) n = xkb_state_key_get_utf8(w->keys, keycode, text, sizeof(text));
    if (n > 0 && n < (int)sizeof(text) && (unsigned char)text[0] >= 32 && (unsigned char)text[0] != 127)
        vivid_text(w->ui, text);
}

static void keymap(void *data, struct wl_keyboard *keyboard, uint32_t format, int32_t handle, uint32_t size) {
    Wayland *w = data;
    (void)keyboard;
    if (format == WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 && size > 1 && size < 16 * 1024 * 1024) {
        char *mapping = mmap(NULL, size, PROT_READ, MAP_PRIVATE, handle, 0);
        if (mapping != MAP_FAILED) {
            struct xkb_keymap *map = xkb_keymap_new_from_buffer(w->xkb, mapping, size - 1,
                XKB_KEYMAP_FORMAT_TEXT_V1, XKB_KEYMAP_COMPILE_NO_FLAGS);
            munmap(mapping, size);
            if (map) {
                xkb_state_unref(w->keys);
                w->keys = xkb_state_new(map);
                xkb_keymap_unref(map);
                w->repeating_key = 0;
            }
        }
    }
    close(handle);
}
static void keyboard_enter(void *data, struct wl_keyboard *keyboard, uint32_t serial,
                           struct wl_surface *surface, struct wl_array *keys) {
    (void)data; (void)keyboard; (void)serial; (void)surface; (void)keys;
}
static void keyboard_leave(void *data, struct wl_keyboard *keyboard, uint32_t serial, struct wl_surface *surface) {
    Wayland *w = data;
    (void)keyboard; (void)serial; (void)surface;
    w->repeating_key = 0;
    if (w->compose) xkb_compose_state_reset(w->compose);
}
static void key_event(void *data, struct wl_keyboard *keyboard, uint32_t serial,
                      uint32_t time, uint32_t key, uint32_t state) {
    Wayland *w = data;
    (void)keyboard; (void)serial; (void)time;
    key += 8;
    if (state == WL_KEYBOARD_KEY_STATE_RELEASED) {
        if (w->repeating_key == key) w->repeating_key = 0;
        return;
    }
    send_key(w, key);
    if (w->repeat_rate > 0 && w->keys && xkb_keymap_key_repeats(xkb_state_get_keymap(w->keys), key)) {
        w->repeating_key = key;
        w->next_repeat = vv_now() + (double)w->repeat_delay / 1000;
    }
}
static void modifiers(void *data, struct wl_keyboard *keyboard, uint32_t serial,
                      uint32_t depressed, uint32_t latched, uint32_t locked, uint32_t group) {
    Wayland *w = data;
    (void)keyboard; (void)serial;
    if (w->keys) xkb_state_update_mask(w->keys, depressed, latched, locked, 0, 0, group);
}
static void repeat_info(void *data, struct wl_keyboard *keyboard, int32_t rate, int32_t delay) {
    Wayland *w = data;
    (void)keyboard;
    w->repeat_rate = rate > 200 ? 200 : rate; w->repeat_delay = delay;
    if (rate <= 0) w->repeating_key = 0;
}
static const struct wl_keyboard_listener keys = {
    .keymap = keymap, .enter = keyboard_enter, .leave = keyboard_leave, .key = key_event,
    .modifiers = modifiers, .repeat_info = repeat_info
};

static void seat_caps(void *data, struct wl_seat *seat, uint32_t caps) {
    Wayland *w = data;
    if ((caps & WL_SEAT_CAPABILITY_POINTER) && !w->pointer) {
        w->pointer = wl_seat_get_pointer(seat);
        if (w->pointer) wl_pointer_add_listener(w->pointer, &mouse, w);
    } else if (!(caps & WL_SEAT_CAPABILITY_POINTER) && w->pointer) {
        wl_pointer_release(w->pointer); w->pointer = NULL; w->pointer_serial = 0;
    }
    if ((caps & WL_SEAT_CAPABILITY_KEYBOARD) && !w->keyboard) {
        w->keyboard = wl_seat_get_keyboard(seat);
        if (w->keyboard) wl_keyboard_add_listener(w->keyboard, &keys, w);
    } else if (!(caps & WL_SEAT_CAPABILITY_KEYBOARD) && w->keyboard) {
        wl_keyboard_release(w->keyboard); w->keyboard = NULL; w->repeating_key = 0;
    }
}
static void seat_name(void *data, struct wl_seat *seat, const char *name) {
    (void)data; (void)seat; (void)name;
}
static const struct wl_seat_listener seats = {.capabilities = seat_caps, .name = seat_name};

static void ping(void *data, struct xdg_wm_base *wm, uint32_t serial) {
    (void)data;
    xdg_wm_base_pong(wm, serial);
}
static const struct xdg_wm_base_listener manager = {.ping = ping};

static void global(void *data, struct wl_registry *registry, uint32_t name,
                   const char *interface, uint32_t version) {
    Wayland *w = data;
    if (!strcmp(interface, wl_compositor_interface.name) && version >= 3)
        w->compositor = wl_registry_bind(registry, name, &wl_compositor_interface, version < 4 ? version : 4);
    else if (!strcmp(interface, wl_shm_interface.name))
        w->shm = wl_registry_bind(registry, name, &wl_shm_interface, 1);
    else if (!strcmp(interface, xdg_wm_base_interface.name)) {
        w->wm = wl_registry_bind(registry, name, &xdg_wm_base_interface, 1);
        if (w->wm) xdg_wm_base_add_listener(w->wm, &manager, w);
    } else if (!strcmp(interface, wl_seat_interface.name) && version >= 5 && !w->seat) {
        w->seat = wl_registry_bind(registry, name, &wl_seat_interface, 5);
        if (w->seat) wl_seat_add_listener(w->seat, &seats, w);
    } else if (!strcmp(interface, wl_output_interface.name) && version >= 2) {
        for (unsigned i = 0; i < sizeof(w->outputs) / sizeof(*w->outputs); ++i) {
            Output *o = &w->outputs[i];
            if (!o->object) {
                o->object = wl_registry_bind(registry, name, &wl_output_interface, 2);
                if (o->object) {
                    o->name = name; o->scale = 1;
                    wl_output_add_listener(o->object, &outputs, w);
                }
                break;
            }
        }
    }
}
static void remove_global(void *data, struct wl_registry *registry, uint32_t name) {
    Wayland *w = data;
    (void)registry;
    for (unsigned i = 0; i < sizeof(w->outputs) / sizeof(*w->outputs); ++i)
        if (w->outputs[i].object && w->outputs[i].name == name) {
            wl_output_destroy(w->outputs[i].object);
            w->outputs[i] = (Output){0};
            if (w->surface) choose_scale(w);
        }
}
static const struct wl_registry_listener registry = {.global = global, .global_remove = remove_global};

static void configure(void *data, struct xdg_surface *shell, uint32_t serial) {
    Wayland *w = data;
    xdg_surface_ack_configure(shell, serial);
    w->configured = w->ui->dirty = true;
}
static const struct xdg_surface_listener shell = {.configure = configure};

static void resize(void *data, struct xdg_toplevel *window, int32_t width, int32_t height, struct wl_array *states) {
    Wayland *w = data;
    (void)window; (void)states;
    if (width > 0 && height > 0) { w->w = (unsigned)width; w->h = (unsigned)height; }
}
static void close_window(void *data, struct xdg_toplevel *window) {
    (void)window;
    ((Wayland *)data)->done = true;
}
static const struct xdg_toplevel_listener toplevel = {.configure = resize, .close = close_window};

static bool connect_host(Wayland *w) {
    w->display = wl_display_connect(NULL);
    if (!w->display) return false;
    w->xkb = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    if (!w->xkb) return false;
    const char *locale = setlocale(LC_CTYPE, "");
    struct xkb_compose_table *table = xkb_compose_table_new_from_locale(
        w->xkb, locale ? locale : "C", XKB_COMPOSE_COMPILE_NO_FLAGS);
    if (table) {
        w->compose = xkb_compose_state_new(table, XKB_COMPOSE_STATE_NO_FLAGS);
        xkb_compose_table_unref(table);
    }
    w->registry = wl_display_get_registry(w->display);
    if (!w->registry) return false;
    wl_registry_add_listener(w->registry, &registry, w);
    if (wl_display_roundtrip(w->display) < 0 || !w->compositor || !w->wm) return false;
    if (w->shm) {
        w->cursor_surface = wl_compositor_create_surface(w->compositor);
        w->cursor_theme = wl_cursor_theme_load(NULL, 24, w->shm);
    }
    w->surface = wl_compositor_create_surface(w->compositor);
    if (!w->surface) return false;
    wl_surface_add_listener(w->surface, &surface_listener, w);
    w->shell = xdg_wm_base_get_xdg_surface(w->wm, w->surface);
    if (!w->shell) return false;
    xdg_surface_add_listener(w->shell, &shell, w);
    w->toplevel = xdg_surface_get_toplevel(w->shell);
    if (!w->toplevel) return false;
    xdg_toplevel_add_listener(w->toplevel, &toplevel, w);
    xdg_toplevel_set_title(w->toplevel, w->ui->app.title ? w->ui->app.title : "Vivid");
    xdg_toplevel_set_app_id(w->toplevel, "vivid");
    xdg_toplevel_set_min_size(w->toplevel, 480, 360);
    wl_surface_commit(w->surface);
    return true;
}

static void disconnect_host(Wayland *w) {
    xkb_compose_state_unref(w->compose);
    xkb_state_unref(w->keys);
    xkb_context_unref(w->xkb);
    if (w->keyboard) wl_keyboard_release(w->keyboard);
    if (w->pointer) wl_pointer_release(w->pointer);
    if (w->seat) wl_seat_release(w->seat);
    if (w->toplevel) xdg_toplevel_destroy(w->toplevel);
    if (w->shell) xdg_surface_destroy(w->shell);
    if (w->surface) wl_surface_destroy(w->surface);
    if (w->cursor_surface) wl_surface_destroy(w->cursor_surface);
    if (w->cursor_theme) wl_cursor_theme_destroy(w->cursor_theme);
    if (w->shm) wl_shm_destroy(w->shm);
    if (w->wm) xdg_wm_base_destroy(w->wm);
    if (w->compositor) wl_compositor_destroy(w->compositor);
    for (unsigned i = 0; i < sizeof(w->outputs) / sizeof(*w->outputs); ++i)
        if (w->outputs[i].object) wl_output_destroy(w->outputs[i].object);
    if (w->registry) wl_registry_destroy(w->registry);
    if (w->display) wl_display_disconnect(w->display);
}

static bool wait_events(Wayland *w, int timeout) {
    if (wl_display_prepare_read(w->display) != 0) return true;
    struct pollfd fd = {.fd = wl_display_get_fd(w->display), .events = POLLIN};
    if (wl_display_flush(w->display) < 0) {
        if (errno != EAGAIN) { wl_display_cancel_read(w->display); return false; }
        fd.events |= POLLOUT;
    }
    int result = poll(&fd, 1, timeout);
    if (result > 0 && (fd.revents & POLLIN)) return wl_display_read_events(w->display) >= 0;
    wl_display_cancel_read(w->display);
    return (result >= 0 || errno == EINTR) && !(fd.revents & (POLLERR | POLLHUP | POLLNVAL));
}

int vv_wayland(Vivid *ui, unsigned limit) {
    Wayland w = {.ui = ui, .scale = 1, .w = ui->app.width ? ui->app.width : 1024,
                 .h = ui->app.height ? ui->app.height : 720};
    if (!connect_host(&w)) { disconnect_host(&w); return 2; }
    VvVk *vk = vv_vk_open(VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME, make_surface, &w, ui->app.instances);
    unsigned frames = 0;
    int result = vk ? 0 : 1;
    while (!result && !w.done && (!limit || frames < limit)) {
        if (wl_display_dispatch_pending(w.display) < 0) { result = 1; break; }
        if (w.done) break;
        const double now = vv_now();
        if (w.repeating_key && now >= w.next_repeat) {
            send_key(&w, w.repeating_key);
            w.next_repeat = now + 1.0 / (double)w.repeat_rate;
        }
        if (w.configured && (limit || vivid_changed(ui))) {
            vivid_frame(ui, (float)w.w, (float)w.h, (float)w.scale, now);
            int drew = vv_vk_draw(vk, ui, w.w * w.scale, w.h * w.scale);
            if (drew > 0) frames++;
            else if (drew < 0) result = 1;
            else ui->dirty = true;
        }
        if (result || (limit && frames >= limit)) break;
        const bool busy = w.configured && (limit || vivid_changed(ui));
        if (!wait_events(&w, busy ? 1 : w.repeating_key ? 8 : -1)) result = 1;
    }
    vv_vk_close(vk);
    disconnect_host(&w);
    if (limit && (frames != limit || vivid_stats(ui).overflow)) result = 1;
    if (result) fputs("Vulkan Wayland presentation failed\n", stderr);
    else if (limit) fprintf(stderr, "Vulkan Wayland submitted %u frames\n", frames);
    return result;
}
#else
typedef int vivid_wayland_unused;
#endif
