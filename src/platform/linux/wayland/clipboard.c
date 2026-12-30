#define _GNU_SOURCE
#if defined(__linux__) && defined(VV_WAYLAND)
#include "wayland.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>

typedef struct { LinuxApp *app; LinuxClip *clip; size_t at; int fd; } Pour;

/* A reader that closes its end early must not end the program with SIGPIPE. */
static ssize_t put(int fd, const void *data, size_t bytes) {
    sigset_t pipes, old, waiting;
    const struct timespec now = {0};
    sigemptyset(&pipes);
    sigaddset(&pipes, SIGPIPE);
    sigemptyset(&waiting);
    sigpending(&waiting);
    const bool before = sigismember(&waiting, SIGPIPE) == 1;
    pthread_sigmask(SIG_BLOCK, &pipes, &old);
    const ssize_t n = write(fd, data, bytes);
    const int why = errno;
    if (n < 0 && why == EPIPE && !before) while (sigtimedwait(&pipes, NULL, &now) < 0 && errno == EINTR) {}
    pthread_sigmask(SIG_SETMASK, &old, NULL);
    errno = why;
    return n;
}

static void end(Pour *p) {
    linux_unwatch(p->app, p->fd);
    close(p->fd);
    linux_clip_drop(p->clip);
    free(p);
}

static void pour(void *data, short events) {
    Pour *p = data;
    (void)events;
    while (p->at < p->clip->bytes) {
        const ssize_t n = put(p->fd, p->clip->data + p->at, p->clip->bytes - p->at);
        if (n > 0) { p->at += (size_t)n; continue; }
        if (n < 0 && errno == EINTR) continue;
        if (n < 0 && errno == EAGAIN) return;
        break;
    }
    end(p);
}

static void serve(LinuxApp *app, LinuxClip *clip, const char *type, int fd) {
    if (clip && !strcmp(type, LINUX_HINT)) {
        LinuxClip *hint = linux_clip("secret", 6, NULL);
        serve(app, hint, "", fd);
        linux_clip_drop(hint);
        return;
    }
    const int flags = fcntl(fd, F_GETFL);
    Pour *p = clip && flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) >= 0 ? malloc(sizeof(*p)) : NULL;
    if (!p) { close(fd); return; }
    *p = (Pour){app, linux_clip_hold(clip), 0, fd};
    if (!linux_watch(app, fd, POLLOUT, pour, p)) end(p);
}

static void drop_clip(Way *x, bool primary) {
    linux_clip_drop(x->data.clips[primary]);
    x->data.clips[primary] = NULL;
}

/* A compositor may refuse a copy without a word, and only its next offer shows that. */
static void judge(Way *x, bool primary) {
    if (!x->data.other[primary] || x->data.asked[primary]) return;
    if (!primary && x->data.source) { wl_data_source_destroy(x->data.source); x->data.source = NULL; }
    if (primary && x->data.primary_source) {
        zwp_primary_selection_source_v1_destroy(x->data.primary_source);
        x->data.primary_source = NULL;
    }
    drop_clip(x, primary);
}

static void seen(void *data, struct wl_callback *callback, uint32_t value) {
    Way *x = way(data);
    const bool primary = callback == x->data.asked[1];
    (void)value;
    x->data.asked[primary] = NULL;
    wl_callback_destroy(callback);
    judge(x, primary);
}

static const struct wl_callback_listener seen_listener = {.done = seen};

static void ask(LinuxApp *app, bool primary) {
    Way *x = way(app);
    if (x->data.asked[primary]) wl_callback_destroy(x->data.asked[primary]);
    x->data.other[primary] = false;
    x->data.asked[primary] = wl_display_sync(x->display);
    if (x->data.asked[primary]) wl_callback_add_listener(x->data.asked[primary], &seen_listener, app);
}

static void chosen(Way *x, bool primary, const void *object) {
    way_offer_free(x->data.offers[primary]);
    x->data.offers[primary] = way_offer_claim(x, object, primary);
    x->data.other[primary] = x->data.offers[primary] &&
        !way_offer_type(x->data.offers[primary], x->data.mark);
    judge(x, primary);
}

static void send(void *data, struct wl_data_source *s, const char *type, int32_t fd) {
    if (s == way(data)->data.source) serve(data, way(data)->data.clips[0], type, fd);
    else close(fd);
}

static void cancelled(void *data, struct wl_data_source *s) {
    Way *x = way(data);
    if (s == x->data.source) { x->data.source = NULL; drop_clip(x, false); }
    wl_data_source_destroy(s);
}

static void target(void *data, struct wl_data_source *s, const char *type) {
    (void)data;
    (void)s;
    (void)type;
}

static void dropped(void *data, struct wl_data_source *s) { (void)data; (void)s; }
static void action(void *data, struct wl_data_source *s, uint32_t which) { (void)data; (void)s; (void)which; }
static const struct wl_data_source_listener source_listener = {
    .target = target, .send = send, .cancelled = cancelled, .dnd_drop_performed = dropped,
    .dnd_finished = dropped, .action = action,
};

static void primary_send(void *data, struct zwp_primary_selection_source_v1 *s,
                         const char *type, int32_t fd) {
    if (s == way(data)->data.primary_source) serve(data, way(data)->data.clips[1], type, fd);
    else close(fd);
}

static void primary_cancelled(void *data, struct zwp_primary_selection_source_v1 *s) {
    Way *x = way(data);
    if (s == x->data.primary_source) { x->data.primary_source = NULL; drop_clip(x, true); }
    zwp_primary_selection_source_v1_destroy(s);
}

static const struct zwp_primary_selection_source_v1_listener primary_source_listener = {
    .send = primary_send, .cancelled = primary_cancelled,
};

static const char *const texts[] = {"text/plain;charset=utf-8", "text/plain", "UTF8_STRING",
    "STRING", "TEXT", NULL};

bool way_offer(LinuxApp *app, LinuxClip *clip, bool primary) {
    Way *x = way(app);
    const char *const picture[] = {clip->type, NULL}, *const *types = clip->type ? picture : texts;
    bool ok = false;
    if (x->serial && !primary && x->data.device) {
        struct wl_data_source *s = wl_data_device_manager_create_data_source(x->copies);
        if ((ok = s != NULL)) {
            wl_data_source_add_listener(s, &source_listener, app);
            for (; *types; ++types) wl_data_source_offer(s, *types);
            if (clip->secret) wl_data_source_offer(s, LINUX_HINT);
            wl_data_source_offer(s, x->data.mark);
            /* While the old source exists, a second copy after the same input would be refused. */
            if (x->data.source) wl_data_source_destroy(x->data.source);
            wl_data_device_set_selection(x->data.device, s, x->serial);
            x->data.source = s;
        }
    } else if (x->serial && primary && x->data.primary) {
        struct zwp_primary_selection_source_v1 *s =
            zwp_primary_selection_device_manager_v1_create_source(x->primaries);
        if ((ok = s != NULL)) {
            zwp_primary_selection_source_v1_add_listener(s, &primary_source_listener, app);
            for (; *types; ++types) zwp_primary_selection_source_v1_offer(s, *types);
            zwp_primary_selection_source_v1_offer(s, x->data.mark);
            if (x->data.primary_source) zwp_primary_selection_source_v1_destroy(x->data.primary_source);
            zwp_primary_selection_device_v1_set_selection(x->data.primary, s, x->serial);
            x->data.primary_source = s;
        }
    }
    if (!ok) { linux_clip_drop(clip); return false; }
    drop_clip(x, primary);
    x->data.clips[primary] = clip;
    ask(app, primary);
    return true;
}

LinuxClip *way_offered(LinuxApp *app, bool primary) { return way(app)->data.clips[primary]; }

static void offer(void *data, struct wl_data_device *d, struct wl_data_offer *o) {
    Way *x = way(data);
    (void)d;
    way_offer_free(x->data.fresh[0]);
    x->data.fresh[0] = way_offer_new(o, NULL);
}

static void selection(void *data, struct wl_data_device *d, struct wl_data_offer *o) {
    (void)d;
    chosen(way(data), false, o);
}

static const struct wl_data_device_listener device_listener = {
    .data_offer = offer, .enter = way_drag_enter, .leave = way_drag_leave, .motion = way_drag_motion,
    .drop = way_drag_drop, .selection = selection,
};

static void primary_offer(void *data, struct zwp_primary_selection_device_v1 *d,
                          struct zwp_primary_selection_offer_v1 *o) {
    Way *x = way(data);
    (void)d;
    way_offer_free(x->data.fresh[1]);
    x->data.fresh[1] = way_offer_new(NULL, o);
}

static void primary_selection(void *data, struct zwp_primary_selection_device_v1 *d,
                              struct zwp_primary_selection_offer_v1 *o) {
    (void)d;
    chosen(way(data), true, o);
}

static const struct zwp_primary_selection_device_v1_listener primary_device_listener = {
    .data_offer = primary_offer, .selection = primary_selection,
};

void way_data_open(LinuxApp *app) {
    Way *x = way(app);
    if (!x->data.mark[0])
        snprintf(x->data.mark, sizeof(x->data.mark), "application/x-vivid-%lx-%llx", (unsigned long)getpid(),
            (unsigned long long)(vv_now() * 1e6));
    if (x->copies && !x->data.device) {
        x->data.device = wl_data_device_manager_get_data_device(x->copies, x->seat);
        if (x->data.device) wl_data_device_add_listener(x->data.device, &device_listener, app);
    }
    if (x->primaries && !x->data.primary) {
        x->data.primary = zwp_primary_selection_device_manager_v1_get_device(x->primaries, x->seat);
        if (x->data.primary)
            zwp_primary_selection_device_v1_add_listener(x->data.primary, &primary_device_listener, app);
    }
}

void way_data_close(LinuxApp *app) {
    Way *x = way(app);
    for (unsigned i = 0; i < app->watch_count; ++i)
        if (app->watches[i].fd >= 0 && app->watches[i].ready == pour) end(app->watches[i].data);
    for (unsigned i = 0; i < 2; ++i) {
        way_offer_free(x->data.offers[i]);
        way_offer_free(x->data.fresh[i]);
        if (x->data.asked[i]) wl_callback_destroy(x->data.asked[i]);
        drop_clip(x, i);
    }
    way_offer_free(x->data.drag);
    if (x->data.source) wl_data_source_destroy(x->data.source);
    if (x->data.primary_source) zwp_primary_selection_source_v1_destroy(x->data.primary_source);
    if (x->data.primary) zwp_primary_selection_device_v1_destroy(x->data.primary);
    if (x->data.device && wl_data_device_get_version(x->data.device) >= WL_DATA_DEVICE_RELEASE_SINCE_VERSION)
        wl_data_device_release(x->data.device);
    else if (x->data.device) wl_data_device_destroy(x->data.device);
    memset(&x->data, 0, sizeof(x->data));
}
#else
typedef int vivid_wayland_clipboard_unused;
#endif
