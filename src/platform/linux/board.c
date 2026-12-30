#if defined(__linux__)
#include "host.h"

static const char *const kinds[VV_FORMATS] = {
    [VV_FORMAT_PNG] = "image/png", [VV_FORMAT_JPEG] = "image/jpeg", [VV_FORMAT_WEBP] = "image/webp",
    [VV_FORMAT_GIF] = "image/gif", [VV_FORMAT_SVG] = "image/svg+xml", [VV_FORMAT_BMP] = "image/bmp",
    [VV_FORMAT_TIFF] = "image/tiff",
};

bool linux_clipboard_set_with(void *data, const char *text, const void *metadata, size_t bytes) {
    LinuxApp *app = data;
    const size_t n = strlen(text);
    LinuxClip *c = app->back && bytes < SIZE_MAX / 4 &&
        n < SIZE_MAX / 4 ? malloc(sizeof(*c) + n + 1 + bytes) : NULL;
    if (!c) return false;
    *c = (LinuxClip){.references = 1, .bytes = n, .extra = bytes};
    memcpy(c->data, text, n + 1);
    memcpy(c->data + n + 1, metadata, bytes);
    return app->back->offer(app, c, false);
}

static void *copy(const void *from, size_t n, size_t *bytes) {
    void *out = n ? malloc(n) : NULL;
    if (!out) return NULL;
    *bytes = n;
    return memcpy(out, from, n);
}

void *linux_clipboard_metadata(void *data, size_t *bytes) {
    LinuxApp *app = data;
    const LinuxClip *own = app->back ? app->back->offered(app, false) : NULL;
    return own ? copy(own->data + own->bytes + 1, own->extra, bytes) : NULL;
}

char *linux_clipboard_files(void *data) {
    static const char *const types[] = {"text/uri-list", NULL};
    LinuxApp *app = data;
    if (!app->back || app->back->offered(app, false)) return NULL;
    size_t bytes = 0;
    char *uris = (char *)app->back->receive(app, types, false, &bytes, NULL);
    char *out = uris ? linux_paths(uris) : NULL;
    free(uris);
    return out;
}

bool linux_clipboard_set_picture(void *data, VividFormat format, const void *bytes, size_t n) {
    LinuxApp *app = data;
    LinuxClip *c = app->back ? linux_clip(bytes, n, kinds[format]) : NULL;
    return c && app->back->offer(app, c, false);
}

static bool named(const char *type, VividFormat *format) {
    for (unsigned i = 0; type && i < VV_FORMATS; ++i)
        if (!strcmp(kinds[i], type)) { *format = (VividFormat)i; return true; }
    return false;
}

void *linux_clipboard_picture(void *data, VividFormat *format, size_t *bytes) {
    LinuxApp *app = data;
    if (!app->back) return NULL;
    const LinuxClip *own = app->back->offered(app, false);
    if (own) return named(own->type, format) ? copy(own->data, own->bytes, bytes) : NULL;
    const char *types[VV_FORMATS + 1] = {NULL};
    unsigned found = 0;
    for (unsigned i = 0; i < VV_FORMATS; ++i) types[i] = kinds[vv_formats[i]];
    uint8_t *out = app->back->receive(app, types, false, bytes, &found);
    if (out) *format = vv_formats[found];
    if (out && *bytes <= VV_PICTURE_BYTES) return out;
    free(out);
    return NULL;
}
#else
typedef int vivid_board_linux_unused;
#endif
