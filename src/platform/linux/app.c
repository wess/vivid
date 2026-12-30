#define _GNU_SOURCE
#if defined(__linux__)
#include "host.h"

#include <errno.h>
#include <sys/eventfd.h>
#include <unistd.h>

const char *vivid_backend(void) { return "Vulkan"; }

void linux_wake(void *data) {
    const uint64_t one = 1;
    const LinuxApp *app = data;
    while (write(app->wake, &one, sizeof(one)) < 0 && errno == EINTR) {}
}

void linux_stop(LinuxApp *app) { app->stopped = true; }

bool linux_watch(LinuxApp *app, int fd, short events, LinuxReady ready, void *data) {
    if (!vv_reserve((void **)&app->watches, &app->watch_capacity, (size_t)app->watch_count + 1,
        sizeof(*app->watches), 1024))
        return false;
    app->watches[app->watch_count++] = (LinuxWatch){fd, events, ready, data};
    return true;
}

/* A watch may remove itself while it runs, so the slot stays until the next sleep. */
void linux_unwatch(LinuxApp *app, int fd) {
    for (unsigned i = 0; i < app->watch_count; ++i) if (app->watches[i].fd == fd) app->watches[i].fd = -1;
}

bool linux_quit(LinuxApp *app) {
    uint64_t at = 0;
    const uint64_t last = app->hub->opened; /* A handler may open and close windows. */
    for (Vivid *ui; (ui = vv_window_after(app->hub, &at, last));) {
        const LinuxWindow *w = linux_find(app, ui);
        if (!w || w->closed) continue;
        ui->keep_open = false;
        vv_app_event(ui, (VividEvent){.kind = VV_QUIT});
        if (ui->keep_open) return false;
    }
    return true;
}

static void discard(LinuxApp *app, LinuxWindow *w) {
    Vivid *ui = w->ui;
    void *state = ui->state;
    void (*release)(void *) = w->release;
    if (w->prompt) w->prompt->closed = true;
    for (unsigned i = 0; i < app->count; ++i) {
        if (app->windows[i]->prompt == w) app->windows[i]->prompt = NULL;
        if (app->windows[i]->parent == w) app->windows[i]->parent = NULL;
    }
    vv_webs_close(ui);
    vv_vk_window_close(app->vk, w->surface);
    char *id = w->id;
    app->back->window_close(w);
    free(id);
    ui->window = NULL;
    ui->shown = (VividWindowState){.hidden = true};
    if (ui != app->main) vivid_destroy(ui);
    if (release) release(state);
}

static void sweep(LinuxApp *app) {
    for (unsigned i = 0; i < app->count;) {
        LinuxWindow *w = app->windows[i];
        if (!w->closed) { ++i; continue; }
        memmove(app->windows + i, app->windows + i + 1, (--app->count - i) * sizeof(*app->windows));
        discard(app, w);
    }
}

static double pump(LinuxApp *app) {
    linux_bus_poll(app);
    double next = app->back->tick(app, vv_now());
    if (app->quitting) {
        app->quitting = false;
        if (linux_quit(app)) linux_stop(app);
    }
    for (unsigned i = 0; i < app->count && !app->stopped; ++i) {
        LinuxWindow *w = app->windows[i];
        if (w->gone && !w->closed) linux_gone(w);
        if (w->closed) continue;
        vivid_poll(w->ui, vv_now());
        if (w->closed) continue;
        const bool visible = app->back->visible(w);
        if (!visible) linux_gpu_shrink(w);
        if (visible && vv_now() < app->retry) next = fmin(next, app->retry);
        else if (visible && (app->limit || vivid_changed(w->ui))) {
            if (app->limit || vv_now() >= w->last + w->interval * 0.95) linux_render(w);
            if (app->limit && app->frames >= app->limit) linux_stop(app);
            if (app->back->visible(w) && (app->limit || vivid_changed(w->ui)))
                next = fmin(next, fmax(app->retry, app->limit ? 0 : w->last + fmax(w->interval, 0.002)));
        }
        next = fmin(next, vivid_deadline(w->ui));
    }
    sweep(app);
    if (!app->count) linux_stop(app);
    return next;
}

static bool rest(LinuxApp *app, double until) {
    enum { DISPLAY, WAKE, FIRST };
    unsigned count = 0;
    for (unsigned i = 0; i < app->watch_count; ++i)
        if (app->watches[i].fd >= 0) app->watches[count++] = app->watches[i];
    app->watch_count = count;
    if (!vv_reserve((void **)&app->polls, &app->poll_capacity, (size_t)count + FIRST,
            sizeof(*app->polls), 2048)) return false;
    struct pollfd *polls = app->polls;
    polls[WAKE] = (struct pollfd){.fd = app->wake, .events = POLLIN};
    for (unsigned i = 0; i < count; ++i)
        polls[FIRST + i] = (struct pollfd){.fd = app->watches[i].fd, .events = app->watches[i].events};
    polls[DISPLAY] = (struct pollfd){0};
    const bool idle = app->back->prepare(app, &polls[DISPLAY]);
    const double left = idle ? fmin(until - vv_now(), 1e6) : 0;
    const struct timespec limit = {left > 0 ? (time_t)left : 0, left > 0 ? (long)(fmod(left, 1) * 1e9) : 0};
    if (ppoll(polls, FIRST + (nfds_t)count, isfinite(until) || !idle ? &limit : NULL, NULL) < 0) {
        if (errno != EINTR) return false;
        for (unsigned i = 0; i < FIRST + count; ++i) polls[i].revents = 0;
    }
    if (!app->back->dispatch(app, polls[DISPLAY].revents)) return false;
    uint64_t woken;
    if (polls[WAKE].revents && read(app->wake, &woken, sizeof(woken)) < 0 &&
            errno != EAGAIN && errno != EINTR) return false;
    for (unsigned i = 0; i < count; ++i) {
        const LinuxWatch watch = app->watches[i];
        if (polls[FIRST + i].revents && watch.fd >= 0) watch.ready(watch.data, polls[FIRST + i].revents);
    }
    return true;
}

LinuxWindow *linux_place(LinuxApp *app, Vivid *ui, LinuxWindow *parent) {
    if (!vv_reserve((void **)&app->windows, &app->capacity, (size_t)app->count + 1,
            sizeof(*app->windows), 256)) return NULL;
    LinuxWindow *w = app->back->window_open(app, ui, parent);
    if (!w) return NULL;
    w->parent = parent;
    if (vv_now() >= app->retry && !linux_gpu_ready(w)) { app->back->window_close(w); return NULL; }
    app->windows[app->count++] = w;
    ui->window = w;
    ui->shown = (VividWindowState){.hidden = true};
    if (!ui->app.hidden) app->back->window_show(w);
    return w;
}

static Vivid *window_open(void *data, Vivid *parent, const VividApp *desc, void *state) {
    LinuxApp *app = data;
    if (app->stopped) return NULL;
    Vivid *ui = vv_window(app->hub, desc, state);
    if (!ui) return NULL;
    if (linux_place(app, ui, linux_find(app, parent))) return ui;
    vivid_destroy(ui);
    return NULL;
}

static bool grip(void *data, Vivid *ui, unsigned edges) {
    LinuxWindow *w = linux_find(data, ui);
    return w && !w->closed && edges && linux_resizable(w) && w->app->back->grip(w, edges);
}

static bool frame(void *data, Vivid *ui, const VividRect *rect, bool move, bool resize) {
    LinuxWindow *w = linux_find(data, ui);
    return w && !w->closed && w->app->back->frame(w, rect, move, resize);
}

static bool title(void *data, Vivid *ui, const char *text) {
    LinuxWindow *w = linux_find(data, ui);
    if (w && !w->closed) w->app->back->title(w, text);
    return w != NULL;
}

static size_t displays(void *data, VividDisplay *out, size_t capacity) {
    LinuxApp *app = data;
    return app->back ? app->back->displays(app, out, out ? capacity : 0) : 0;
}

static void input_moved(void *data, Vivid *ui, bool active, VividRect caret) {
    LinuxWindow *w = linux_find(data, ui);
    if (!active) active = vv_text_spot(ui, &caret);
    if (w && !w->closed) w->app->back->caret(w, active, caret);
}

static bool keyboard(void *data, VividKeyboardLayout *out) {
    LinuxApp *app = data;
    return app->back && app->back->keyboard(app, out);
}

static uint32_t key_at(void *data, VividKeyboardKey us) {
    LinuxApp *app = data;
    const uint32_t scan = vv_place_scan(us);
    return app->back && scan ? app->back->key_at(app, scan + 8) : 0;
}

static void close_app(void *data) {
    LinuxApp *app = data;
    close(app->wake);
    free(app->windows);
    free(app->watches);
    free(app->polls);
    free(app);
}

static const VvHost services = {
    .close = close_app, .wake = linux_wake, .clipboard_set = linux_clipboard_set,
    .clipboard_set_secret = linux_clipboard_set_secret, .clipboard = linux_clipboard,
    .clipboard_set_image = linux_clipboard_set_image, .clipboard_image = linux_clipboard_image,
    .open = linux_open, .pick = linux_pick, .prompt = linux_prompt, .secret_set = linux_secret_set,
    .secret = linux_secret, .secret_delete = linux_secret_delete, .window_open = window_open,
    .window = linux_command, .window_grip = grip, .window_frame = frame, .title = title, .displays = displays,
    .cursor = linux_cursor, .input_moved = input_moved, .app_path = linux_app_path, .helper = linux_helper,
    .gpu = linux_gpu, .window_decorations = linux_window_decorations,
    .window_decorate = linux_window_decorate, .window_inset = linux_window_inset,
    .window_menu = linux_window_menu, .window_backdrop = linux_window_backdrop,
    .window_native = linux_window_native, .window_display = linux_window_display, .windows = linux_windows,
    .window_active = linux_window_active, .window_app_id = linux_window_app_id,
    .clipboard_set_with = linux_clipboard_set_with, .clipboard_metadata = linux_clipboard_metadata,
    .clipboard_files = linux_clipboard_files, .clipboard_set_picture = linux_clipboard_set_picture,
    .clipboard_picture = linux_clipboard_picture, .keyboard = keyboard, .key_at = key_at,
};

static bool attach(LinuxApp *app, const LinuxBackend *back) {
    app->back = back;
    if (back->open(app)) return true;
    app->back = NULL;
    return false;
}

static bool join(LinuxApp *app) {
#if defined(VV_WAYLAND)
    if ((getenv("WAYLAND_DISPLAY") || getenv("WAYLAND_SOCKET")) && attach(app, &linux_wayland)) return true;
#endif
    if (getenv("DISPLAY") && attach(app, &linux_x11)) return true;
    fputs("Cannot connect to a Wayland or X11 display\n", stderr);
    return false;
}

static void finish(LinuxApp *app) {
    app->stopped = true;
    for (unsigned i = 0; i < app->count; ++i) app->windows[i]->closed = true;
    sweep(app);
    linux_bus_close(app);
    vv_vk_close(app->vk);
    app->vk = NULL;
    if (app->back) app->back->close(app);
    app->back = NULL;
    app->host.capture = NULL;
}

int vv_native(Vivid *ui, unsigned limit) {
    LinuxApp *app = calloc(1, sizeof(*app));
    if (!app) return 1;
    *app = (LinuxApp){.host = services, .hub = ui->hub, .main = ui, .limit = limit,
        .wake = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK)};
    if (app->wake < 0) { free(app); return 1; }
    vv_adopt(ui->hub, &app->host, app);
    bool ok = join(app) && (app->vk = vv_vk_open(app->back->extension));
    if (ok) {
        if (app->back->capture) app->host.capture = app->back->capture(app);
        ui->hub->keep_pixels = false;
        ui->hub->dark = false;
        linux_bus_open(app);
        linux_settings(app);
        ok = linux_place(app, ui, NULL) != NULL;
        if (!ok) fputs("Cannot open a window\n", stderr);
    }
    while (ok && !app->stopped) {
        const double next = pump(app);
        if (app->stopped || rest(app, next)) continue;
        fputs("The connection to the display was lost\n", stderr);
        app->result = 1;
        linux_stop(app);
    }
    const unsigned frames = app->frames;
    finish(app);
    const int result = ok ? app->result : 1;
    if (limit && !result) {
        if (vivid_stats(ui).overflow || frames < limit) return 1;
        fprintf(stderr, "%s submitted %u frames\n", vivid_backend(), frames);
    }
    return result;
}
#else
typedef int vivid_app_linux_unused;
#endif
