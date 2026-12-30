#if defined(__linux__) && defined(VV_WAYLAND)
#include "wayland.h"

#if defined(VV_SHAPE)
static bool shaped(LinuxApp *app, VividCursor cursor) {
    static const uint32_t shapes[] = {
#define S(name) WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_##name
        [VV_CURSOR_AUTO] = S(DEFAULT), [VV_CURSOR_ARROW] = S(DEFAULT), [VV_CURSOR_TEXT] = S(TEXT),
        [VV_CURSOR_CROSSHAIR] = S(CROSSHAIR), [VV_CURSOR_GRABBING] = S(GRABBING), [VV_CURSOR_GRAB] = S(GRAB),
        [VV_CURSOR_POINTER] = S(POINTER), [VV_CURSOR_WEST] = S(W_RESIZE), [VV_CURSOR_EAST] = S(E_RESIZE),
        [VV_CURSOR_EASTWEST] = S(EW_RESIZE), [VV_CURSOR_NORTH] = S(N_RESIZE), [VV_CURSOR_SOUTH] = S(S_RESIZE),
        [VV_CURSOR_NORTHSOUTH] = S(NS_RESIZE), [VV_CURSOR_NESW] = S(NESW_RESIZE),
        [VV_CURSOR_NWSE] = S(NWSE_RESIZE), [VV_CURSOR_COLUMN] = S(COL_RESIZE),
        [VV_CURSOR_ROW] = S(ROW_RESIZE), [VV_CURSOR_VERTICAL_TEXT] = S(VERTICAL_TEXT),
        [VV_CURSOR_FORBIDDEN] = S(NOT_ALLOWED), [VV_CURSOR_ALIAS] = S(ALIAS), [VV_CURSOR_COPY] = S(COPY),
        [VV_CURSOR_MENU] = S(CONTEXT_MENU),
#undef S
    };
    Way *x = way(app);
    if (!x->shapes) return false;
    if (!x->pointer.shape)
        x->pointer.shape = wp_cursor_shape_manager_v1_get_pointer(x->shapes, x->pointer.object);
    if (!x->pointer.shape) return false;
    const uint32_t shape = (unsigned)cursor < sizeof(shapes) / sizeof(*shapes) ? shapes[cursor] : 0;
    wp_cursor_shape_device_v1_set_shape(x->pointer.shape, x->pointer.entered,
        shape ? shape : WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_DEFAULT);
    return true;
}
#else
static bool shaped(LinuxApp *app, VividCursor cursor) { (void)app; (void)cursor; return false; }
#endif

static struct wl_cursor_image *drawn(Way *x, VividCursor cursor, int scale) {
    const char *asked = getenv("XCURSOR_SIZE");
    const long size = asked ? strtol(asked, NULL, 10) : 0;
    const int want = (size > 0 && size <= 512 ? (int)size : 24) * scale;
    if (!x->shm) return NULL;
    if (!x->pointer.theme || x->pointer.theme_size != want) {
        if (x->pointer.theme) wl_cursor_theme_destroy(x->pointer.theme);
        x->pointer.theme = wl_cursor_theme_load(getenv("XCURSOR_THEME"), want, x->shm);
        x->pointer.theme_size = want;
    }
    if (!x->pointer.theme) return NULL;
    struct wl_cursor *found = wl_cursor_theme_get_cursor(x->pointer.theme, linux_cursor_name(cursor));
    if (!found) found = wl_cursor_theme_get_cursor(x->pointer.theme, linux_cursor_old(cursor));
    if (!found) found = wl_cursor_theme_get_cursor(x->pointer.theme, "left_ptr");
    return found && found->image_count ? found->images[0] : NULL;
}

void way_cursor_set(LinuxApp *app, VividCursor cursor, float scale) {
    Way *x = way(app);
    if (!x->pointer.object || !x->pointer.over) return;
    if (cursor == VV_CURSOR_NONE) {
        wl_pointer_set_cursor(x->pointer.object, x->pointer.entered, NULL, 0, 0);
        return;
    }
    if (shaped(app, cursor)) return;
    int by = (int)ceilf(scale);
    struct wl_cursor_image *image = drawn(x, cursor, by);
    struct wl_buffer *buffer = image ? wl_cursor_image_get_buffer(image) : NULL;
    if (!x->pointer.image) x->pointer.image = wl_compositor_create_surface(x->compositor);
    if (!buffer || !x->pointer.image) return;
    if (image->width % (unsigned)by || image->height % (unsigned)by) by = 1;
    wl_surface_set_buffer_scale(x->pointer.image, by);
    wl_surface_attach(x->pointer.image, buffer, 0, 0);
    wl_surface_damage(x->pointer.image, 0, 0, INT32_MAX, INT32_MAX);
    wl_surface_commit(x->pointer.image);
    wl_pointer_set_cursor(x->pointer.object, x->pointer.entered, x->pointer.image, (int)image->hotspot_x / by,
        (int)image->hotspot_y / by);
}

void way_cursor(LinuxWindow *w, VividCursor cursor) {
    const Way *x = way(w->app);
    if (x->pointer.over == (WayWindow *)w && !x->pointer.bar) way_cursor_set(w->app, cursor, w->scale);
}
#else
typedef int vivid_wayland_cursor_unused;
#endif
