#if defined(__APPLE__)
#include "host.h"

static const char metadata_type[] = "dev.vivid.metadata";
static const char *const kinds[] = {
    [VV_FORMAT_PNG] = "public.png", [VV_FORMAT_JPEG] = "public.jpeg",
    [VV_FORMAT_WEBP] = "org.webmproject.webp", [VV_FORMAT_GIF] = "com.compuserve.gif",
    [VV_FORMAT_SVG] = "public.svg-image", [VV_FORMAT_BMP] = "com.microsoft.bmp",
    [VV_FORMAT_TIFF] = "public.tiff",
};

static id board(void) { return M0(id, CLASS("NSPasteboard"), "generalPasteboard"); }

static bool put(const char *type, const void *bytes, size_t n) {
    id data = M2(id, CLASS("NSData"), "dataWithBytes:length:", const void *, Ulong, bytes, n);
    return data && M2(BOOL, board(), "setData:forType:", id, id, data, vv_objc_string(type));
}

static void *get(const char *type, size_t most, size_t *bytes) {
    id data = M1(id, board(), "dataForType:", id, vv_objc_string(type));
    const size_t n = data ? M0(Ulong, data, "length") : 0;
    void *out = n && n <= most ? malloc(n) : NULL;
    if (!out) return NULL;
    memcpy(out, M0(const void *, data, "bytes"), n);
    *bytes = n;
    return out;
}

bool mac_clipboard_set_with(void *data, const char *text, const void *metadata, size_t bytes) {
    if (!mac_clipboard_set(data, text, false)) return false;
    id pool = vv_objc_pool();
    const bool ok = put(metadata_type, metadata, bytes);
    vv_objc_drain(pool);
    return ok;
}

void *mac_clipboard_metadata(void *data, size_t *bytes) {
    (void)data;
    id pool = vv_objc_pool();
    void *out = get(metadata_type, VV_METADATA_BYTES, bytes);
    vv_objc_drain(pool);
    return out;
}

char *mac_clipboard_files(void *data) {
    (void)data;
    id pool = vv_objc_pool();
    char *out = mac_paths(board());
    vv_objc_drain(pool);
    return out;
}

bool mac_clipboard_set_picture(void *data, VividFormat format, const void *bytes, size_t n) {
    (void)data;
    id pool = vv_objc_pool();
    M0(long, board(), "clearContents");
    const bool ok = put(kinds[format], bytes, n);
    vv_objc_drain(pool);
    return ok;
}

void *mac_clipboard_picture(void *data, VividFormat *format, size_t *bytes) {
    (void)data;
    id pool = vv_objc_pool();
    void *out = NULL;
    for (unsigned i = 0; i < VV_FORMATS && !out; ++i) {
        *format = vv_formats[i];
        out = get(kinds[*format], VV_PICTURE_BYTES, bytes);
    }
    vv_objc_drain(pool);
    return out;
}
#else
typedef int vivid_board_mac_unused;
#endif
