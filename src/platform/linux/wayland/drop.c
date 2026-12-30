#if defined(__linux__) && defined(VV_WAYLAND)
#include "wayland.h"

static const char files[] = "text/uri-list";

static void finish(Way *x) {
    way_offer_free(x->data.drag);
    x->data.drag = NULL;
    x->data.over = NULL;
}

void way_drag_leave(void *data, struct wl_data_device *device) {
    Way *x = way(data);
    Vivid *ui = x->data.over ? linux_live(&x->data.over->base) : NULL;
    (void)device;
    finish(x);
    if (ui) vivid_drag_files(ui, 0, 0, false);
}

void way_drag_motion(void *data, struct wl_data_device *device, uint32_t time, wl_fixed_t px, wl_fixed_t py) {
    Way *x = way(data);
    Vivid *ui = x->data.over ? linux_live(&x->data.over->base) : NULL;
    (void)device; (void)time;
    x->data.at = (VividPoint){(float)wl_fixed_to_double(px), (float)wl_fixed_to_double(py)};
    if (ui) vivid_drag_files(ui, x->data.at.x, x->data.at.y, true);
}

void way_drag_enter(void *data, struct wl_data_device *device, uint32_t serial, struct wl_surface *surface,
                    wl_fixed_t px, wl_fixed_t py, struct wl_data_offer *object) {
    LinuxApp *app = data;
    Way *x = way(app);
    bool bar = false;
    WayWindow *w = way_find(app, surface, &bar);
    finish(x);
    x->data.drag = way_offer_claim(x, object, false);
    if (!x->data.drag) return;
    const char *type = way_offer_type(x->data.drag, files);
    const bool ok = w && !bar && linux_live(&w->base) && type;
    wl_data_offer_accept(object, serial, ok ? type : NULL);
    if (wl_data_offer_get_version(object) >= WL_DATA_OFFER_SET_ACTIONS_SINCE_VERSION) {
        const uint32_t action = ok ? WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY :
            WL_DATA_DEVICE_MANAGER_DND_ACTION_NONE;
        wl_data_offer_set_actions(object, action, action);
    }
    if (!ok) return;
    x->data.over = w;
    way_drag_motion(data, device, 0, px, py);
}

void way_drag_drop(void *data, struct wl_data_device *device) {
    Way *x = way(data);
    WayWindow *w = x->data.over;
    size_t bytes = 0;
    (void)device;
    const char *type = way_offer_type(x->data.drag, files);
    if (!w || !type) { finish(x); return; }
    struct wl_data_offer *object = x->data.drag->data;
    uint8_t *uris = way_offer_read(x, x->data.drag, type, &bytes);
    char *paths = uris ? linux_paths((const char *)uris) : NULL;
    if (paths && wl_data_offer_get_version(object) >= WL_DATA_OFFER_FINISH_SINCE_VERSION)
        wl_data_offer_finish(object);
    const VividPoint at = x->data.at;
    finish(x);
    Vivid *ui = linux_live(&w->base);
    if (ui && paths) vivid_drop_files(ui, at.x, at.y, paths);
    else if (ui) vivid_drag_files(ui, 0, 0, false);
    free(paths);
    free(uris);
}
#else
typedef int vivid_wayland_drop_unused;
#endif
