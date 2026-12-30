#include "../devtools.h"
#include <vivid/window.h>

struct VvDevWindow {
    VvDevWindow *next;
    VividDevTools tools;
    Vivid *window;
};

static bool alive(const VvDev *dev, const Vivid *ui) {
    for (unsigned i = 0; i < dev->hub->window_count; ++i) if (dev->hub->windows[i] == ui) return true;
    return false;
}

static bool event(Vivid *ui, const VividEvent *e, void *context) {
    const VvDevWindow *w = context;
    const bool handled = w->tools.on && w->tools.on(ui, e, w->tools.context);
    if (e->kind == VV_DISMISS && !handled) vivid_window(ui, VV_WINDOW_CLOSE);
    return handled || e->kind == VV_DISMISS;
}

static void view(Vivid *ui, const void *state) {
    const VvDevWindow *w = state;
    VividDevTools p = w->tools;
    p.on = event;
    p.context = (void *)(uintptr_t)w;
    p.action = 0;
    vivid_devtools(ui, VV_ROOT, p);
    const VvPanel *made = vv_dev(ui)->panels;
    while (made && made->ui != ui) made = made->next;
    if (made && !made->target) vivid_post(ui, 1, NULL, NULL);
}

static bool update(void *state, VividEvent e) {
    (void)state;
    if (e.kind == VV_MESSAGE && e.action == 1) vivid_window(e.ui, VV_WINDOW_CLOSE);
    return false;
}

Vivid *vivid_devtools_open(Vivid *ui, VividDevTools p) {
    VvDev *dev = vv_dev_make(ui, (VividDevLimits){0});
    if (!dev) return NULL;
    VvDevWindow *w = dev->windows;
    while (w && alive(dev, w->window)) w = w->next;
    if (!w) {
        w = calloc(1, sizeof(*w));
        if (!w) return NULL;
        w->next = dev->windows;
        dev->windows = w;
    }
    w->tools = p;
    w->tools.window = ui;
    w->tools.dock = VV_DEV_WINDOW;
    w->tools.key = w->tools.tooltip = NULL;
    w->tools.id = p.id ? p.id : vivid_key(p.key ? p.key : "devtools");
    w->window = vivid_open(ui, &(VividApp){.title = "Developer tools", .width = 1000, .height = 700,
        .min_width = 480, .min_height = 320, .view = view, .update = update,
        .clear = vivid_theme(ui)->body}, w);
    return w->window;
}

void vv_dev_windows_free(VvDev *dev) {
    while (dev->windows) {
        VvDevWindow *next = dev->windows->next;
        free(dev->windows);
        dev->windows = next;
    }
}
