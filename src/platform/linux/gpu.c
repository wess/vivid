#if defined(__linux__)
#include "host.h"

bool linux_gpu_ready(LinuxWindow *w) {
    LinuxApp *app = w->app;
    const bool clear = w->ui->app.backdrop != VV_BACKDROP_OPAQUE;
    if (!app->vk) app->vk = vv_vk_open(app->back->extension);
    if (w->surface && w->clear != clear) { vv_vk_window_close(app->vk, w->surface); w->surface = NULL; }
    w->clear = clear;
    if (app->vk && !w->surface)
        w->surface = vv_vk_window(app->vk, app->back->surface, w, (VvVkOptions){
            .transparent = clear, .paced = app->back->paced});
    return w->surface != NULL;
}

/* A GPU can be unplugged, and a driver can reset. */
void linux_gpu_lost(LinuxWindow *w) {
    enum { MOST = 8 };
    LinuxApp *app = w->app;
    w->losses++;
    app->retry = vv_now() + 0.05 * (double)(1u << w->losses);
    for (unsigned i = 0; i < app->count; ++i) {
        vv_vk_window_close(app->vk, app->windows[i]->surface);
        app->windows[i]->surface = NULL;
    }
    vv_vk_close(app->vk);
    app->vk = NULL;
    vv_images_lost(app->hub);
    vv_dirty_all(app->hub);
    if (w->losses < MOST) return;
    fputs("Vulkan: the GPU does not come back\n", stderr);
    app->result = 1;
    linux_quit(app);
    linux_stop(app);
}

void linux_gpu_shrink(LinuxWindow *w) {
    if (!w->app->back->away(w) || !vv_vk_shrink(w->app->vk, w->surface)) return;
    w->ui->dirty = true;
}
#else
typedef int vivid_gpu_linux_unused;
#endif
