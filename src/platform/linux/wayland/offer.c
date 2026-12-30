#define _GNU_SOURCE
#if defined(__linux__) && defined(VV_WAYLAND)
#include "wayland.h"

#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

static void type(WayOffer *o, const char *name) {
    if (o->count >= sizeof(o->types) / sizeof(*o->types) || strlen(name) > 255) return;
    if ((o->types[o->count] = vv_strdup(name))) o->count++;
}

static void data_type(void *data, struct wl_data_offer *o, const char *name) { (void)o; type(data, name); }

static void primary_type(void *data, struct zwp_primary_selection_offer_v1 *o, const char *name) {
    (void)o;
    type(data, name);
}

static void actions(void *data, struct wl_data_offer *o, uint32_t all) { (void)data; (void)o; (void)all; }
static const struct wl_data_offer_listener data_listener = {.offer = data_type,
    .source_actions = actions, .action = actions};
static const struct zwp_primary_selection_offer_v1_listener primary_listener = {.offer = primary_type};

WayOffer *way_offer_new(struct wl_data_offer *data, struct zwp_primary_selection_offer_v1 *primary) {
    WayOffer *o = calloc(1, sizeof(*o));
    if (!o) {
        if (data) wl_data_offer_destroy(data);
        if (primary) zwp_primary_selection_offer_v1_destroy(primary);
        return NULL;
    }
    o->data = data;
    o->primary = primary;
    if (data) wl_data_offer_add_listener(data, &data_listener, o);
    if (primary) zwp_primary_selection_offer_v1_add_listener(primary, &primary_listener, o);
    return o;
}

void way_offer_free(WayOffer *o) {
    if (!o) return;
    if (o->data) wl_data_offer_destroy(o->data);
    if (o->primary) zwp_primary_selection_offer_v1_destroy(o->primary);
    for (unsigned i = 0; i < o->count; ++i) free(o->types[i]);
    free(o);
}

WayOffer *way_offer_claim(Way *x, const void *object, bool primary) {
    WayOffer *o = x->data.fresh[primary];
    if (!object || !o || (primary ? (const void *)o->primary : (const void *)o->data) != object) return NULL;
    x->data.fresh[primary] = NULL;
    return o;
}

const char *way_offer_type(const WayOffer *o, const char *name) {
    for (unsigned i = 0; o && i < o->count; ++i) if (!strcasecmp(o->types[i], name)) return o->types[i];
    return NULL;
}

/* The other program may never finish, and the window waits. */
static uint8_t *drain(int fd, size_t *bytes) {
    enum { MOST = 256 * 1024 * 1024 };
    const double until = vv_now() + LINUX_TRANSFER, patience = 2;
    double heard = vv_now();
    uint8_t *out = NULL;
    size_t used = 0, capacity = 0;
    for (;;) {
        if (capacity - used < 2) {
            const size_t next = capacity ? capacity * 2 : 16384;
            uint8_t *grown = next <= MOST ? realloc(out, next) : NULL;
            if (!grown) break;
            out = grown;
            capacity = next;
        }
        struct pollfd p = {.fd = fd, .events = POLLIN};
        const double left = fmin(until, heard + patience) - vv_now();
        const int ready = left > 0 ? poll(&p, 1, (int)(left * 1000) + 1) : 0;
        if (ready < 0 && errno == EINTR) continue;
        if (ready <= 0) break;
        const ssize_t got = read(fd, out + used, capacity - used - 1);
        if (got < 0 && (errno == EINTR || errno == EAGAIN)) continue;
        if (got < 0) break;
        if (!got) { out[used] = 0; *bytes = used; return out; }
        used += (size_t)got;
        heard = vv_now();
    }
    free(out);
    return NULL;
}

static bool flush(struct wl_display *display) {
    struct pollfd p = {.fd = wl_display_get_fd(display), .events = POLLOUT};
    while (wl_display_flush(display) < 0)
        if (errno != EAGAIN || poll(&p, 1, 2000) <= 0) return false;
    return true;
}

uint8_t *way_offer_read(Way *x, WayOffer *o, const char *name, size_t *bytes) {
    int ends[2];
    *bytes = 0;
    if (pipe2(ends, O_CLOEXEC)) return NULL;
    if (o->data) wl_data_offer_receive(o->data, name, ends[1]);
    else zwp_primary_selection_offer_v1_receive(o->primary, name, ends[1]);
    const bool sent = flush(x->display);
    close(ends[1]);
    uint8_t *out = sent ? drain(ends[0], bytes) : NULL;
    close(ends[0]);
    return out;
}

uint8_t *way_receive(LinuxApp *app, const char *const *types, bool primary, size_t *bytes, unsigned *which) {
    Way *x = way(app);
    WayOffer *o = x->data.offers[primary];
    *bytes = 0;
    for (unsigned i = 0; types[i]; ++i) {
        const char *type = way_offer_type(o, types[i]);
        if (!type) continue;
        if (which) *which = i;
        return way_offer_read(x, o, type, bytes);
    }
    return NULL;
}
#else
typedef int vivid_wayland_offer_unused;
#endif
