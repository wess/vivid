#if defined(__linux__)
#include "image.h"
#include "library.h"

#include <pthread.h>

typedef struct Loader Loader;
typedef struct Movie Movie;
typedef struct Cursor Cursor;
typedef struct Pixbuf Pixbuf;
typedef struct { long seconds, microseconds; } Moment;
enum { CHUNK = 4096, BUDGET = 512 * 1024 * 1024 };

static struct {
    bool ready;
    Loader *(*open)(void);
    int (*write)(Loader *, const uint8_t *, size_t, void **);
    int (*close)(Loader *, void **);
    void (*resize)(Loader *, int, int);
    Movie *(*movie)(Loader *);
    Pixbuf *(*still)(Loader *);
    Cursor *(*start)(Movie *, const Moment *);
    int (*advance)(Cursor *, const Moment *);
    int (*delay)(Cursor *);
    Pixbuf *(*frame)(Cursor *);
    int (*width)(const Pixbuf *);
    int (*height)(const Pixbuf *);
    int (*stride)(const Pixbuf *);
    int (*channels)(const Pixbuf *);
    int (*bits)(const Pixbuf *);
    const uint8_t *(*pixels)(const Pixbuf *);
    Pixbuf *(*wrap)(const uint8_t *, int, int, int, int, int, int, void (*)(uint8_t *, void *), void *);
    int (*save)(Pixbuf *, char **, size_t *, const char *, void **, ...);
    unsigned long (*connect)(void *, const char *, void (*)(void), void *, void (*)(void *, void *), int);
    void (*unref)(void *);
    void (*release)(void *);
} api;

static void load(void) {
    const LinuxSymbol pixbuf[] = {
        {"gdk_pixbuf_loader_new", &api.open}, {"gdk_pixbuf_loader_write", &api.write},
        {"gdk_pixbuf_loader_close", &api.close}, {"gdk_pixbuf_loader_set_size", &api.resize},
        {"gdk_pixbuf_loader_get_animation", &api.movie}, {"gdk_pixbuf_loader_get_pixbuf", &api.still},
        {"gdk_pixbuf_animation_get_iter", &api.start}, {"gdk_pixbuf_animation_iter_advance", &api.advance},
        {"gdk_pixbuf_animation_iter_get_delay_time", &api.delay}, {"gdk_pixbuf_animation_iter_get_pixbuf",
        &api.frame}, {"gdk_pixbuf_get_width", &api.width}, {"gdk_pixbuf_get_height", &api.height},
        {"gdk_pixbuf_get_rowstride", &api.stride}, {"gdk_pixbuf_get_n_channels", &api.channels},
        {"gdk_pixbuf_get_bits_per_sample", &api.bits}, {"gdk_pixbuf_read_pixels", &api.pixels},
        {"gdk_pixbuf_new_from_data", &api.wrap}, {"gdk_pixbuf_save_to_buffer", &api.save},
    };
    const LinuxSymbol object[] = {{"g_signal_connect_data", &api.connect}, {"g_object_unref", &api.unref}};
    const LinuxSymbol glib[] = {{"g_free", &api.release}};
    api.ready = linux_library("libglib-2.0.so.0", glib, 1) && linux_library("libgobject-2.0.so.0", object,
        2) && linux_library("libgdk_pixbuf-2.0.so.0", pixbuf, sizeof(pixbuf) / sizeof(*pixbuf));
}

static bool ready(void) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, load);
    return api.ready;
}

static void prepared(Loader *loader, int w, int h, void *data) {
    if (w > 0 && h > 0 && w <= VV_IMAGE_SIDE && h <= VV_IMAGE_SIDE) return;
    *(bool *)data = true;
    api.resize(loader, 0, 0);
}

static size_t blocks(const uint8_t *data, size_t bytes, size_t at) {
    while (at < bytes && data[at]) at += (size_t)data[at] + 1;
    return at + 1;
}

static unsigned number(const uint8_t *d) { return d[0] | (unsigned)d[1] << 8; }

/* gdk-pixbuf writes out of bounds for a frame that starts outside the picture. */
static unsigned gif(const uint8_t *d, size_t n) {
    unsigned frames = 0;
    if (n < 13) return 0;
    const unsigned w = number(d + 6), h = number(d + 8);
    bool inside = true;
    size_t at = 13 + (d[10] & 0x80 ? (size_t)3 << ((d[10] & 7) + 1) : 0);
    while (at + 1 < n) {
        if (d[at] == 0x21) at = blocks(d, n, at + 2);
        else if (d[at] == 0x2c && at + 10 < n) {
            if (number(d + at + 5) > VV_IMAGE_SIDE || number(d + at + 7) > VV_IMAGE_SIDE) return 0;
            inside = inside && number(d + at + 1) < w && number(d + at + 3) < h;
            frames += inside;
            at = blocks(d, n, at + 11 + (d[at + 9] & 0x80 ? (size_t)3 << ((d[at + 9] & 7) + 1) : 0));
        } else if (d[at] == 0x3b) break;
        else at++;
    }
    return frames;
}

static unsigned webp(const uint8_t *d, size_t n) {
    unsigned frames = 0;
    if (n < 21 || memcmp(d + 12, "VP8X", 4) || !(d[20] & 2)) return 1;
    for (size_t at = 12; at + 8 <= n;) {
        const size_t size = d[at + 4] | (size_t)d[at + 5] << 8 | (size_t)d[at + 6] << 16 |
            (size_t)d[at + 7] << 24;
        frames += !memcmp(d + at, "ANMF", 4);
        at += 8 + size + (size & 1);
    }
    return frames;
}

static unsigned count(const uint8_t *d, size_t n) {
    return n > 6 && !memcmp(d, "GIF8", 4) ? gif(d, n) :
           n > 12 && !memcmp(d, "RIFF", 4) && !memcmp(d + 8, "WEBP", 4) ? webp(d, n) : 1;
}

static bool store(const Pixbuf *p, const VvDecoded *out, uint8_t *to) {
    const int channels = p ? api.channels(p) : 0;
    if (!p || api.bits(p) != 8 || (channels != 3 && channels != 4) || api.width(p) != (int)out->width ||
        api.height(p) != (int)out->height) return false;
    const uint8_t *from = api.pixels(p);
    const size_t stride = (size_t)api.stride(p);
    for (unsigned y = 0; y < out->height; ++y, from += stride)
        for (unsigned x = 0; x < out->width; ++x, to += 4) {
            memcpy(to, from + x * (unsigned)channels, 3);
            to[3] = channels == 4 ? from[x * 4 + 3] : 255;
        }
    return true;
}

static bool room(const Pixbuf *first, unsigned frames, VvDecoded *out) {
    const int w = api.width(first), h = api.height(first);
    if (w < 1 || h < 1 || w > VV_IMAGE_SIDE || h > VV_IMAGE_SIDE) return false;
    const size_t size = (size_t)w * (size_t)h * 4, most = BUDGET / size;
    if (frames > most) frames = (unsigned)most;
    out->width = (unsigned)w;
    out->height = (unsigned)h;
    out->rgba = frames ? malloc(frames * size) : NULL;
    out->delays = calloc((size_t)frames + 1, sizeof(float));
    return out->rgba && out->delays;
}

static void frames(Loader *loader, unsigned wanted, VvDecoded *out) {
    const Pixbuf *still = api.still(loader);
    if (!still || !room(still, wanted, out)) return;
    const size_t size = (size_t)out->width * out->height * 4;
    Movie *movie = wanted > 1 ? api.movie(loader) : NULL;
    if (!movie) { out->frames = store(still, out, out->rgba); return; }
    Moment now = {0, 0};
    Cursor *cursor = api.start(movie, &now);
    now.microseconds = 1000; /* Some loaders change frames just after the time they give. */
    if (wanted > BUDGET / size) wanted = (unsigned)(BUDGET / size);
    while (cursor && out->frames < wanted && store(api.frame(cursor), out, out->rgba + out->frames * size)) {
        const int delay = api.delay(cursor);
        /* Browsers slow very short delays too. */
        out->delays[out->frames++] = delay < 20 ? 0.1f : (float)delay / 1000;
        if (delay < 0) break;
        now.microseconds += (long)(delay < 1 ? 1 : delay) * 1000;
        now.seconds += now.microseconds / 1000000;
        now.microseconds %= 1000000;
        api.advance(cursor, &now);
    }
    if (cursor) api.unref(cursor);
}

bool vv_decode(const void *data, size_t bytes, unsigned max_frames, VvDecoded *out) {
    *out = (VvDecoded){0};
    const unsigned found = data && bytes ? count(data, bytes) : 0;
    if (!found || !max_frames || !ready()) return false;
    Loader *loader = api.open();
    if (!loader) return false;
    bool refused = false, ok = true;
    void (*handler)(void);
    void (*callback)(Loader *, int, int, void *) = prepared;
    memcpy(&handler, &callback, sizeof(handler));
    api.connect(loader, "size-prepared", handler, &refused, NULL, 0);
    for (size_t at = 0; at < bytes && ok && !refused; at += CHUNK)
        ok = api.write(loader, (const uint8_t *)data + at, bytes - at < CHUNK ? bytes - at : CHUNK, NULL);
    ok = api.close(loader, NULL) && ok && !refused;
    if (ok) frames(loader, found < max_frames ? found : max_frames, out);
    api.unref(loader);
    if (out->frames) return true;
    free(out->rgba);
    free(out->delays);
    *out = (VvDecoded){0};
    return false;
}

uint8_t *linux_png(unsigned w, unsigned h, const uint8_t *rgba, size_t *bytes) {
    char *found = NULL;
    size_t n = 0;
    Pixbuf *p = ready() ? api.wrap(rgba, 0, 1, 8, (int)w, (int)h, (int)w * 4, NULL, NULL) : NULL;
    uint8_t *out = NULL;
    if (p && api.save(p, &found, &n, "png", NULL, NULL) && n && (out = malloc(n))) {
        memcpy(out, found, n);
        *bytes = n;
    }
    if (found) api.release(found);
    if (p) api.unref(p);
    return out;
}
#else
typedef int vivid_image_linux_unused;
#endif
