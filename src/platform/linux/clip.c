#if defined(__linux__)
#include "host.h"
#include "image.h"

LinuxClip *linux_clip(const void *data, size_t bytes, const char *type) {
    LinuxClip *c = bytes < SIZE_MAX / 2 ? malloc(sizeof(*c) + bytes + 1) : NULL;
    if (!c) return NULL;
    *c = (LinuxClip){.references = 1, .type = type, .bytes = bytes};
    memcpy(c->data, data, bytes);
    c->data[bytes] = 0;
    return c;
}

LinuxClip *linux_clip_hold(LinuxClip *c) { if (c) c->references++; return c; }
void linux_clip_drop(LinuxClip *c) { if (c && !--c->references) free(c); }

bool linux_clipboard_set(void *data, const char *text, bool primary) {
    LinuxApp *app = data;
    LinuxClip *c = app->back ? linux_clip(text, strlen(text), NULL) : NULL;
    return c && app->back->offer(app, c, primary);
}

bool linux_clipboard_set_secret(void *data, const char *text) {
    LinuxApp *app = data;
    LinuxClip *c = app->back ? linux_clip(text, strlen(text), NULL) : NULL;
    if (c) c->secret = true;
    return c && app->back->offer(app, c, false);
}

char *linux_clipboard(void *data, bool primary) {
    static const char *const types[] = {"text/plain;charset=utf-8", "UTF8_STRING",
        "text/plain", "STRING", NULL};
    LinuxApp *app = data;
    if (!app->back) return NULL;
    const LinuxClip *own = app->back->offered(app, primary);
    if (own) return own->type ? NULL : vv_strdup((const char *)own->data);
    size_t bytes = 0;
    char *text = (char *)app->back->receive(app, types, primary, &bytes, NULL);
    char *out = text ? linux_clean(text) : NULL;
    free(text);
    return out;
}

bool linux_clipboard_set_image(void *data, unsigned w, unsigned h, const uint8_t *rgba) {
    LinuxApp *app = data;
    size_t bytes = 0;
    uint8_t *png = app->back ? linux_png(w, h, rgba, &bytes) : NULL;
    LinuxClip *c = png ? linux_clip(png, bytes, "image/png") : NULL;
    free(png);
    return c && app->back->offer(app, c, false);
}

uint8_t *linux_clipboard_image(void *data, unsigned *w, unsigned *h) {
    static const char *const types[] = {"image/png", "image/jpeg", "image/webp",
        "image/bmp", "image/tiff", NULL};
    LinuxApp *app = data;
    if (!app->back) return NULL;
    const LinuxClip *own = app->back->offered(app, false);
    VvDecoded d = {0};
    if (own) {
        if (own->type) vv_decode_upright(own->data, own->bytes, 1, &d);
    } else {
        size_t bytes = 0;
        uint8_t *found = app->back->receive(app, types, false, &bytes, NULL);
        if (found) vv_decode_upright(found, bytes, 1, &d);
        free(found);
    }
    free(d.delays);
    *w = d.width;
    *h = d.height;
    return d.rgba;
}
#else
typedef int vivid_clip_linux_unused;
#endif
