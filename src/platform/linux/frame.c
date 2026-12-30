#if defined(__linux__)
#include "host.h"

bool linux_own(const LinuxWindow *w) { return linux_undecorated(&w->ui->app) && !w->framed; }

float linux_shadow(const LinuxWindow *w, unsigned edge) {
    const float least = fminf((float)w->width, (float)w->height) / w->scale;
    return linux_own(w) && !(w->tiled & edge) && 2 * w->inset < least ? w->inset : 0;
}

static LinuxWindow *open(void *data, const Vivid *ui) {
    LinuxWindow *w = linux_find(data, ui);
    return w && !w->closed ? w : NULL;
}

void linux_window_decorations(void *data, const Vivid *ui, VividDecorations *out) {
    const LinuxWindow *w = linux_find(data, ui);
    if (!w) return;
    *out = (VividDecorations){.own = linux_own(w), .tiled = w->tiled, .inset = w->inset,
        .menu = !(w->lacks & LINUX_MENU), .minimize = !(w->lacks & LINUX_MINIMIZE),
        .maximize = !(w->lacks & LINUX_MAXIMIZE), .fullscreen = !(w->lacks & LINUX_FULLSCREEN)};
}

bool linux_window_decorate(void *data, Vivid *ui) {
    LinuxWindow *w = open(data, ui);
    if (!w || ui->app.kind == VV_WINDOW_POPUP) return false;
    if (!w->framed) w->grips = ui->app.frame == VV_FRAME_HIDDEN ? 15 : 0;
    w->app->back->decorate(w);
    linux_wake(w->app);
    return true;
}

bool linux_window_inset(void *data, Vivid *ui, float points) {
    LinuxWindow *w = open(data, ui);
    if (!w) return false;
    if (w->inset == points) return true;
    w->inset = points;
    ui->dirty = true;
    w->app->back->refit(w);
    linux_wake(w->app);
    return true;
}

bool linux_window_menu(void *data, Vivid *ui, VividPoint at) {
    LinuxWindow *w = open(data, ui);
    if (!w || w->lacks & LINUX_MENU || !w->app->back->menu(w, at)) return false;
    linux_wake(w->app);
    return true;
}

bool linux_window_backdrop(void *data, Vivid *ui) {
    LinuxWindow *w = open(data, ui);
    if (!w || !w->app->back->backdrop(w)) return false;
    linux_wake(w->app);
    return true;
}

bool linux_window_native(void *data, const Vivid *ui, VividNative *out) {
    const LinuxWindow *w = open(data, ui);
    if (w) w->app->back->native(w, out);
    return w != NULL;
}

bool linux_window_display(void *data, const Vivid *ui, VividDisplay *out) {
    const LinuxWindow *w = open(data, ui);
    return w && !w->ui->shown.hidden && w->app->back->display(w, out);
}

size_t linux_windows(void *data, Vivid **out, size_t capacity) {
    LinuxApp *app = data;
    return app->back && app->back->order ? app->back->order(app, out, capacity) : 0;
}

Vivid *linux_window_active(void *data) {
    LinuxApp *app = data;
    const LinuxWindow *w = NULL;
    if (app->back && app->back->focus) w = app->back->focus(app);
    else
        for (unsigned i = 0; !w && i < app->count; ++i)
            if (app->windows[i]->ui->shown.active) w = app->windows[i];
    while (w && w->release) w = w->parent;
    return w && !w->closed ? w->ui : NULL;
}

const char *linux_id(const LinuxWindow *w) { return w->id ? w->id : w->ui->app.id; }

bool linux_window_app_id(void *data, Vivid *ui, const char *id) {
    LinuxWindow *w = open(data, ui);
    char *next = w ? vv_strdup(id) : NULL;
    if (!next) return false;
    free(w->id);
    w->id = next;
    w->app->back->named(w);
    linux_wake(w->app);
    return true;
}

bool linux_gpu(void *data, VividGpu *out) {
    const LinuxApp *app = data;
    return app->vk && vv_vk_about(app->vk, out);
}
#else
typedef int vivid_frame_linux_unused;
#endif
