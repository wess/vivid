#if defined(__linux__)
#include "host.h"

LinuxWindow *linux_find(const LinuxApp *app, const Vivid *ui) {
    for (unsigned i = 0; ui && i < app->count; ++i) if (app->windows[i]->ui == ui) return app->windows[i];
    return NULL;
}

Vivid *linux_live(const LinuxWindow *w) { return w && !w->closed && !w->prompt ? w->ui : NULL; }

VividSize linux_least(const VividApp *a) {
    if (a->fixed_size)
        return (VividSize){a->width ? (float)a->width : 1024, a->height ? (float)a->height : 720};
    return (VividSize){a->min_width ? (float)a->min_width : a->kind ? 1 : 480,
                       a->min_height ? (float)a->min_height : a->kind ? 1 : 360};
}

VividSize linux_most(const VividApp *a) {
    if (a->fixed_size) return linux_least(a);
    return (VividSize){a->max_width ? (float)a->max_width : 0, a->max_height ? (float)a->max_height : 0};
}

bool linux_undecorated(const VividApp *a) {
    return a->frame != VV_FRAME_SYSTEM || a->kind == VV_WINDOW_POPUP;
}

bool linux_resizable(const LinuxWindow *w) {
    const VividApp *a = &w->ui->app;
    return !a->fixed_size && a->kind != VV_WINDOW_POPUP && !w->ui->shown.maximized &&
        !w->ui->shown.fullscreen;
}

void linux_ask(LinuxWindow *w) {
    if (w->closed || w->prompt || !vv_close_window(w->ui)) return;
    if (w->ui->app.stay_open) w->app->back->command(w, VV_WINDOW_HIDE);
    else w->closed = true;
}

void linux_active(LinuxWindow *w, bool active) {
    if (w->closed || w->ui->shown.active == active) return;
    vv_activate(w->ui, active);
}

void linux_state(LinuxWindow *w, VividWindowState s) {
    const VividWindowState *old = &w->ui->shown;
    s.active = old->active;
    s.edited = old->edited;
    if (s.maximized != old->maximized || s.fullscreen != old->fullscreen) w->ui->dirty = true;
    w->ui->shown = s;
    if (w->ui->app.restore && !w->closed && !s.hidden && !s.fullscreen && !s.minimized)
        *w->ui->app.restore = s.frame;
}

void linux_resized(LinuxWindow *w, unsigned width, unsigned height, float scale) {
    if (w->width == width && w->height == height && w->scale == scale) return;
    w->width = width;
    w->height = height;
    w->scale = scale;
    w->ui->dirty = true;
}

void linux_render(LinuxWindow *w) {
    LinuxApp *app = w->app;
    if (w->closed || !w->width || !w->height) return;
    if (w->drawing || vv_busy(w->ui)) { w->ui->dirty = true; return; }
    if (!linux_gpu_ready(w)) { linux_gpu_lost(w); return; }
    w->drawing = true;
    int drew = 0;
    const bool built = vivid_frame(w->ui, (float)w->width / w->scale,
        (float)w->height / w->scale, w->scale, vv_now());
    if (built) {
        app->back->drawing(w);
        drew = vv_vk_draw(app->vk, w->surface, w->ui, w->width, w->height);
        app->back->drew(w, drew > 0);
    }
    w->drawing = false;
    w->last = vv_now();
    if (!built) app->retry = vv_now() + 0.5;
    if (drew < 0) { linux_gpu_lost(w); return; }
    if (!drew) { w->ui->dirty = true; return; }
    app->frames++;
    w->losses = 0;
    if (!w->drawn++) vv_ready(w->ui);
}

bool linux_command(void *data, Vivid *ui, VividCommand command) {
    LinuxApp *app = data;
    if (!app->back) return false;
    if (command == VV_APP_QUIT) { app->quitting = true; linux_wake(app); return true; }
    LinuxWindow *w = linux_find(app, ui);
    if (!w || w->closed) return false;
    if (command == VV_WINDOW_CLOSE) { linux_ask(w); linux_wake(app); return true; }
    const bool ok = app->back->command(w, command);
    linux_wake(app);
    return ok;
}
#else
typedef int vivid_window_linux_unused;
#endif
