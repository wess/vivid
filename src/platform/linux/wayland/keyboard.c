#if defined(__linux__) && defined(VV_WAYLAND)
#include "wayland.h"

#include <sys/mman.h>
#include <unistd.h>

static const char *locale(void) {
    static const char *const names[] = {"LC_ALL", "LC_CTYPE", "LANG"};
    for (size_t i = 0; i < 3; ++i) {
        const char *value = getenv(names[i]);
        if (value && *value) return value;
    }
    return "C.UTF-8";
}

static void forget(Way *x) {
    xkb_compose_state_unref(x->keys.compose);
    xkb_state_unref(x->keys.state);
    xkb_keymap_unref(x->keys.map);
    x->keys.compose = NULL;
    x->keys.state = NULL;
    x->keys.map = NULL;
    x->keys.repeating = 0;
}

static struct xkb_compose_state *compose(struct xkb_context *context) {
    struct xkb_compose_table *table = xkb_compose_table_new_from_locale(context, locale(),
        XKB_COMPOSE_COMPILE_NO_FLAGS);
    if (!table) return NULL;
    struct xkb_compose_state *state = xkb_compose_state_new(table, XKB_COMPOSE_STATE_NO_FLAGS);
    xkb_compose_table_unref(table);
    return state;
}

static xkb_layout_index_t layout(const Way *x) {
    return xkb_state_serialize_layout(x->keys.state, XKB_STATE_LAYOUT_EFFECTIVE);
}

bool way_keyboard(LinuxApp *app, VividKeyboardLayout *out) {
    const Way *x = way(app);
    const char *name = x->keys.state ? xkb_keymap_layout_get_name(x->keys.map, layout(x)) : NULL;
    vv_layout_set(out, name, name);
    return out->id[0] != 0;
}

static void changed(LinuxApp *app) {
    Way *x = way(app);
    VividKeyboardLayout now = {0};
    const uint64_t before = x->keys.layout;
    x->keys.layout = way_keyboard(app, &now) ? vv_hash(1, now.id, strlen(now.id)) : 0;
    if (before && x->keys.layout != before) vv_keyboard_changed(app->hub);
}

static uint32_t character(const Way *x, uint32_t code) {
    const xkb_keysym_t *syms;
    const xkb_layout_index_t now = xkb_state_key_get_layout(x->keys.state, code);
    if (now == XKB_LAYOUT_INVALID || xkb_keymap_key_get_syms_by_level(x->keys.map, code, now, 0, &syms) != 1)
        return 0;
    return xkb_keysym_to_utf32(syms[0]);
}

uint32_t way_key_at(LinuxApp *app, uint32_t code) {
    return way(app)->keys.state ? character(way(app), code) : 0;
}

static void keymap(void *data, struct wl_keyboard *k, uint32_t format, int fd, uint32_t size) {
    Way *x = way(data);
    (void)k;
    const bool ok = format == WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 && size && size < 16u * 1024 * 1024;
    char *text = ok ? mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0) : MAP_FAILED;
    close(fd);
    if (text == MAP_FAILED) return;
    if (!x->keys.context) x->keys.context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    struct xkb_keymap *map = x->keys.context ? xkb_keymap_new_from_buffer(x->keys.context, text,
        strnlen(text, size), XKB_KEYMAP_FORMAT_TEXT_V1, XKB_KEYMAP_COMPILE_NO_FLAGS) : NULL;
    munmap(text, size);
    struct xkb_state *state = map ? xkb_state_new(map) : NULL;
    if (!state) { xkb_keymap_unref(map); return; }
    forget(x);
    x->keys.map = map;
    x->keys.state = state;
    x->keys.compose = compose(x->keys.context);
    changed(data);
}

static VividKeyboardKey key(const Way *x, uint32_t code) {
    const xkb_keysym_t sym = xkb_state_key_get_one_sym(x->keys.state, code);
    if (sym >= 0xff80 && sym <= 0xffbd) return linux_key(sym);
    const xkb_layout_index_t count = xkb_keymap_num_layouts_for_key(x->keys.map, code);
    const xkb_layout_index_t now = xkb_state_key_get_layout(x->keys.state, code);
    VividKeyboardKey found = (VividKeyboardKey)0;
    for (xkb_layout_index_t i = 0; !found && now != XKB_LAYOUT_INVALID && i <= count; ++i) {
        const xkb_keysym_t *syms;
        if (xkb_keymap_key_get_syms_by_level(x->keys.map, code, i ? i - 1 : now, 0, &syms) == 1)
            found = linux_key(syms[0]);
    }
    return found || !sym ? found : linux_key_place(code);
}

static void press(Way *x, uint32_t code, bool repeat) {
    LinuxWindow *w = &x->keys.focus->base;
    const xkb_keysym_t sym = xkb_state_key_get_one_sym(x->keys.state, code);
    char text[128] = "";
    enum xkb_compose_status status = XKB_COMPOSE_NOTHING;
    if (x->keys.compose && xkb_compose_state_feed(x->keys.compose, sym) == XKB_COMPOSE_FEED_ACCEPTED)
        status = xkb_compose_state_get_status(x->keys.compose);
    if (status == XKB_COMPOSE_COMPOSING || status == XKB_COMPOSE_CANCELLED) return;
    if (status == XKB_COMPOSE_COMPOSED) {
        xkb_compose_state_get_utf8(x->keys.compose, text, sizeof(text));
        linux_key_down(w, (VividKeystroke){.text = text});
        return;
    }
    if (xkb_state_key_get_utf8(x->keys.state, code, text, sizeof(text)) >= (int)sizeof(text)) text[0] = 0;
    linux_key_down(w, (VividKeystroke){.key = key(x, code), .modifiers = x->modifiers, .text = text,
        .repeat = repeat, .base = character(x, code), .typed = xkb_keysym_to_utf32(sym),
        .position = vv_scan_place(code - 8)});
}

/* A modifier that is still held goes on in another window, so it wasn't pressed alone here. */
static void gone(const WayWindow *w) {
    if (w->base.closed) return;
    w->base.ui->lone.used = true;
    vivid_modifiers(w->base.ui, 0);
}

static void enter(void *data, struct wl_keyboard *k, uint32_t serial, struct wl_surface *surface,
                  struct wl_array *keys) {
    LinuxApp *app = data;
    (void)k; (void)keys;
    way(app)->serial = serial;
    way(app)->keys.focus = way_find(app, surface, NULL);
    way(app)->keys.since = vv_now();
    way(app)->keys.fresh = true;
}

static void leave(void *data, struct wl_keyboard *k, uint32_t serial, struct wl_surface *surface) {
    Way *x = way(data);
    WayWindow *w = x->keys.focus;
    (void)k; (void)serial; (void)surface;
    x->keys.focus = NULL;
    x->keys.repeating = 0;
    x->modifiers = 0;
    if (x->keys.compose) xkb_compose_state_reset(x->keys.compose);
    if (w) gone(w);
}

static void typed(void *data, struct wl_keyboard *k, uint32_t serial, uint32_t time,
                  uint32_t raw, uint32_t state) {
    Way *x = way(data);
    const uint32_t code = raw + 8;
    (void)k; (void)time;
    x->serial = serial;
    if (!x->keys.focus || !x->keys.state) return;
    if (state != WL_KEYBOARD_KEY_STATE_PRESSED) {
        if (x->keys.repeating == code) x->keys.repeating = 0;
        Vivid *ui = linux_live(&x->keys.focus->base);
        const VividKeystroke stroke = {.key = key(x, code), .base = character(x, code)};
        const VividKeyboardKey found = vv_typed(&stroke).key;
        if (ui && found) vivid_key_up(ui, found, x->modifiers);
        return;
    }
    if (xkb_keymap_key_repeats(x->keys.map, code) && x->keys.rate > 0) {
        x->keys.repeating = code;
        x->keys.next = vv_now() + x->keys.delay / 1000.0;
    }
    press(x, code, false);
}

static void modifiers(void *data, struct wl_keyboard *k, uint32_t serial, uint32_t depressed,
                      uint32_t latched, uint32_t locked, uint32_t group) {
    Way *x = way(data);
    struct xkb_state *s = x->keys.state;
    static const struct { const char *name; unsigned bit; } names[] = {
        {XKB_MOD_NAME_SHIFT, VV_SHIFT}, {XKB_MOD_NAME_CTRL, VV_CONTROL}, {XKB_MOD_NAME_ALT, VV_ALT},
        {XKB_MOD_NAME_LOGO, VV_SUPER}, {XKB_MOD_NAME_CAPS, VV_CAPS},
    };
    (void)k; (void)serial;
    if (!s) return;
    xkb_state_update_mask(s, depressed, latched, locked, 0, 0, group);
    changed(data);
    const bool fresh = x->keys.fresh;
    x->keys.fresh = false;
    unsigned now = 0;
    for (size_t i = 0; i < sizeof(names) / sizeof(*names); ++i)
        if (xkb_state_mod_name_is_active(s, names[i].name, XKB_STATE_MODS_EFFECTIVE) > 0) now |= names[i].bit;
    if (now == x->modifiers) return;
    x->modifiers = now;
    Vivid *ui = x->keys.focus ? linux_live(&x->keys.focus->base) : NULL;
    if (!ui) return;
    vivid_modifiers(ui, now);
    if (fresh) ui->lone.used = true;
}

static void repeat(void *data, struct wl_keyboard *k, int32_t rate, int32_t delay) {
    Way *x = way(data);
    (void)k;
    x->keys.rate = rate > 0 && rate <= 1000 ? rate : 0;
    x->keys.delay = delay > 0 ? delay : 0;
    if (!x->keys.rate) x->keys.repeating = 0;
}

static const struct wl_keyboard_listener listener = {
    .keymap = keymap, .enter = enter, .leave = leave, .key = typed,
    .modifiers = modifiers, .repeat_info = repeat,
};

double way_keyboard_tick(LinuxApp *app, double now) {
    Way *x = way(app);
    if (!x->keys.repeating || !x->keys.focus) return INFINITY;
    if (now >= x->keys.next) {
        const double step = 1.0 / x->keys.rate;
        x->keys.next = x->keys.next + step > now ? x->keys.next + step : now + step;
        press(x, x->keys.repeating, true);
    }
    return x->keys.repeating ? x->keys.next : INFINITY;
}

void way_keyboard_open(LinuxApp *app) {
    Way *x = way(app);
    if (x->keys.object) return;
    x->keys.rate = 25;
    x->keys.delay = 600;
    x->keys.object = wl_seat_get_keyboard(x->seat);
    if (x->keys.object) wl_keyboard_add_listener(x->keys.object, &listener, app);
}

void way_keyboard_close(LinuxApp *app) {
    Way *x = way(app);
    if (!x->keys.object) return;
    if (x->keys.focus) gone(x->keys.focus);
    if (x->seat_version >= WL_KEYBOARD_RELEASE_SINCE_VERSION) wl_keyboard_release(x->keys.object);
    else wl_keyboard_destroy(x->keys.object);
    forget(x);
    xkb_context_unref(x->keys.context);
    memset(&x->keys, 0, sizeof(x->keys));
    x->modifiers = 0;
}
#else
typedef int vivid_wayland_keyboard_unused;
#endif
