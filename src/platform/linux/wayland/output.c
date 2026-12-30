#if defined(__linux__) && defined(VV_WAYLAND)
#include "wayland.h"

static void geometry(void *data, struct wl_output *o, int32_t x, int32_t y, int32_t w, int32_t h,
                     int32_t subpixel, const char *make, const char *model, int32_t transform) {
    WayOutput *out = data;
    (void)o; (void)w; (void)h; (void)subpixel; (void)make; (void)transform;
    if (out->logical) return;
    out->x = x;
    out->y = y;
    if (!out->label[0]) snprintf(out->label, sizeof(out->label), "%s", model);
}

static void mode(void *data, struct wl_output *o, uint32_t flags, int32_t w, int32_t h, int32_t refresh) {
    WayOutput *out = data;
    (void)o; (void)refresh;
    if (flags & WL_OUTPUT_MODE_CURRENT) { out->wide = w; out->high = h; }
}

static void done(void *data, struct wl_output *o) { (void)data; (void)o; }

static void scale(void *data, struct wl_output *o, int32_t value) {
    (void)o;
    if (value >= 1 && value <= 8) ((WayOutput *)data)->scale = value;
}

#if defined(WL_OUTPUT_NAME_SINCE_VERSION)
static void name(void *data, struct wl_output *o, const char *text) {
    WayOutput *out = data;
    (void)o;
    snprintf(out->label, sizeof(out->label), "%s", text);
}

static void description(void *data, struct wl_output *o, const char *text) {
    (void)data;
    (void)o;
    (void)text;
}
#endif

static const struct wl_output_listener listener = {
    .geometry = geometry, .mode = mode, .done = done, .scale = scale,
#if defined(WL_OUTPUT_NAME_SINCE_VERSION)
    .name = name, .description = description,
#endif
};

static void position(void *data, struct zxdg_output_v1 *o, int32_t x, int32_t y) {
    WayOutput *out = data;
    (void)o;
    out->x = x;
    out->y = y;
}

static void size(void *data, struct zxdg_output_v1 *o, int32_t w, int32_t h) {
    WayOutput *out = data;
    (void)o;
    out->w = w;
    out->h = h;
}

static void ready(void *data, struct zxdg_output_v1 *o) { (void)data; (void)o; }
static void label(void *data, struct zxdg_output_v1 *o, const char *text) { (void)data; (void)o; (void)text; }
static const struct zxdg_output_v1_listener logical_listener = {
    .logical_position = position, .logical_size = size, .done = ready, .name = label, .description = label,
};

void way_output_add(Way *x, uint32_t id, uint32_t version) {
    unsigned i = 0;
    while (i < WAY_OUTPUTS && x->outputs[i].object) i++;
    if (i == WAY_OUTPUTS) return;
    const uint32_t most = (uint32_t)wl_output_interface.version < 4 ? (uint32_t)wl_output_interface.version :
        4;
    WayOutput *out = &x->outputs[i];
    *out = (WayOutput){.name = id, .scale = 1};
    out->object = wl_registry_bind(x->registry, id, &wl_output_interface, version < most ? version : most);
    if (!out->object) return;
    wl_output_add_listener(out->object, &listener, out);
    way_output_logical(x);
}

void way_output_logical(Way *x) {
    for (unsigned i = 0; x->outputs_manager && i < WAY_OUTPUTS; ++i) {
        WayOutput *out = &x->outputs[i];
        if (!out->object || out->logical) continue;
        out->logical = zxdg_output_manager_v1_get_xdg_output(x->outputs_manager, out->object);
        if (out->logical) zxdg_output_v1_add_listener(out->logical, &logical_listener, out);
    }
}

bool way_output_remove(LinuxApp *app, uint32_t id) {
    Way *x = way(app);
    for (unsigned i = 0; i < WAY_OUTPUTS; ++i) {
        WayOutput *out = &x->outputs[i];
        if (!out->object || out->name != id) continue;
        if (out->logical) zxdg_output_v1_destroy(out->logical);
        if (wl_output_get_version(out->object) >= WL_OUTPUT_RELEASE_SINCE_VERSION)
            wl_output_release(out->object);
        else wl_output_destroy(out->object);
        *out = (WayOutput){0};
        for (unsigned w = 0; w < app->count; ++w)
            ((WayWindow *)app->windows[w])->entered &= ~(UINT32_C(1) << i);
        return true;
    }
    return false;
}

int way_output_scale(const Way *x, uint32_t entered) {
    int best = 0;
    for (unsigned i = 0; i < WAY_OUTPUTS; ++i)
        if (x->outputs[i].object && (!entered || entered >> i & 1) && x->outputs[i].scale > best)
            best = x->outputs[i].scale;
    return best ? best : 1;
}

static VividDisplay describe(const WayOutput *o, float left, float top, bool primary) {
    const float w = o->w > 0 ? (float)o->w : (float)o->wide / (float)o->scale;
    const float h = o->h > 0 ? (float)o->h : (float)o->high / (float)o->scale;
    const float ratio = w > 0 && h > 0 ? (float)(o->wide > o->high ? o->wide : o->high) / (w > h ? w : h) : 1;
    const VividRect r = {(float)o->x - left, (float)o->y - top, w, h};
    VividDisplay d = {.bounds = r, .work = r, .scale = ratio, .primary = primary};
    snprintf(d.name, sizeof(d.name), "%s", o->label);
    vv_display_id(d.id, o->label);
    return d;
}

size_t way_displays(LinuxApp *app, VividDisplay *out, size_t capacity) {
    const Way *x = way(app);
    size_t count = 0;
    float left = 0, top = 0;
    for (unsigned i = 0; i < WAY_OUTPUTS; ++i) {
        const WayOutput *o = &x->outputs[i];
        if (!o->object) continue;
        if (!count) { left = (float)o->x; top = (float)o->y; }
        if (count < capacity) out[count] = describe(o, left, top, count == 0);
        count++;
    }
    return count;
}

bool way_window_display(const LinuxWindow *window, VividDisplay *out) {
    const WayWindow *w = (const WayWindow *)window;
    const Way *x = way_of(w);
    const WayOutput *first = NULL;
    for (unsigned i = 0; i < WAY_OUTPUTS; ++i) {
        const WayOutput *o = &x->outputs[i];
        if (!o->object) continue;
        if (!first) first = o;
        if (!(w->entered >> i & 1)) continue;
        *out = describe(o, (float)first->x, (float)first->y, o == first);
        return true;
    }
    return false;
}
#else
typedef int vivid_wayland_output_unused;
#endif
