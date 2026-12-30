#if defined(_WIN32)
#include "host.h"

#include <ole2.h>

static UINT metadata_format(void) { return RegisterClipboardFormatW(L"Vivid Metadata"); }

static UINT known(VividFormat format) {
    switch (format) {
        case VV_FORMAT_PNG: return RegisterClipboardFormatW(L"PNG");
        case VV_FORMAT_JPEG: return RegisterClipboardFormatW(L"JFIF");
        case VV_FORMAT_GIF: return RegisterClipboardFormatW(L"GIF");
        case VV_FORMAT_WEBP: return RegisterClipboardFormatW(L"image/webp");
        case VV_FORMAT_SVG: return RegisterClipboardFormatW(L"image/svg+xml");
        case VV_FORMAT_TIFF: return CF_TIFF;
        case VV_FORMAT_BMP: return CF_DIB;
    }
    return 0;
}

bool win_clipboard_put_metadata(const void *metadata, size_t bytes) {
    const uint64_t size = bytes;
    uint8_t *all = malloc(sizeof(size) + bytes);
    if (!all) return false;
    memcpy(all, &size, sizeof(size));
    memcpy(all + sizeof(size), metadata, bytes);
    const bool ok = win_clipboard_put(metadata_format(), all, sizeof(size) + bytes);
    free(all);
    return ok;
}

static void *copy(const void *from, size_t n, size_t *bytes) {
    void *out = n ? malloc(n) : NULL;
    if (!out) return NULL;
    *bytes = n;
    return memcpy(out, from, n);
}

static void *with(UINT format, void *(*take)(const uint8_t *data, size_t size, size_t *bytes),
                  size_t *bytes) {
    const HGLOBAL memory = format && IsClipboardFormatAvailable(format) ? GetClipboardData(format) : NULL;
    const uint8_t *data = memory ? GlobalLock(memory) : NULL;
    if (!data) return NULL;
    void *out = take(data, GlobalSize(memory), bytes);
    GlobalUnlock(memory);
    return out;
}

static void *sized(const uint8_t *data, size_t size, size_t *bytes) {
    uint64_t n = 0;
    if (size < sizeof(n)) return NULL;
    memcpy(&n, data, sizeof(n));
    return n <= size - sizeof(n) && n <= VV_METADATA_BYTES ? copy(data + sizeof(n), (size_t)n, bytes) : NULL;
}

void *win_clipboard_metadata(void *data, size_t *bytes) {
    if (!IsClipboardFormatAvailable(metadata_format()) || !win_clipboard_open(data)) return NULL;
    void *out = with(metadata_format(), sized, bytes);
    CloseClipboard();
    return out;
}

char *win_clipboard_files(void *data) {
    if (!IsClipboardFormatAvailable(CF_HDROP) || !win_clipboard_open(data)) return NULL;
    const HANDLE drop = GetClipboardData(CF_HDROP);
    char *out = drop ? win_paths(drop) : NULL;
    CloseClipboard();
    return out;
}

/* The clipboard holds a bitmap file without its first header. */
static bool put_bitmap(const uint8_t *file, size_t n) {
    BITMAPFILEHEADER lead;
    if (n < sizeof(lead)) return false;
    memcpy(&lead, file, sizeof(lead));
    const size_t start = win_bitmap_start(file + sizeof(lead), n - sizeof(lead));
    if (lead.bfType != 0x4d42 || !start || lead.bfOffBits >= n || lead.bfOffBits < sizeof(lead) + start)
        return false;
    const size_t pixels = n - lead.bfOffBits;
    uint8_t *dib = malloc(start + pixels);
    if (!dib) return false;
    memcpy(dib, file + sizeof(lead), start);
    memcpy(dib + start, file + lead.bfOffBits, pixels);
    const bool ok = win_clipboard_put(CF_DIB, dib, start + pixels);
    free(dib);
    return ok;
}

bool win_clipboard_set_picture(void *data, VividFormat format, const void *bytes, size_t n) {
    if (!win_clipboard_open(data)) return false;
    const bool ok = EmptyClipboard() &&
        (format == VV_FORMAT_BMP ? put_bitmap(bytes, n) : win_clipboard_put(known(format), bytes, n));
    CloseClipboard();
    return ok;
}

static void *whole(const uint8_t *data, size_t size, size_t *bytes) {
    return size <= VV_PICTURE_BYTES ? copy(data, size, bytes) : NULL;
}

static void *text(const uint8_t *data, size_t size, size_t *bytes) {
    while (size && !data[size - 1]) size--;
    return whole(data, size, bytes);
}

static void *bitmap(const uint8_t *data, size_t size, size_t *bytes) {
    uint8_t *out = size <= VV_PICTURE_BYTES ? win_bitmap_file(data, size) : NULL;
    if (out) *bytes = size + sizeof(BITMAPFILEHEADER);
    return out;
}

void *win_clipboard_picture(void *data, VividFormat *format, size_t *bytes) {
    void *out = NULL;
    if (!win_clipboard_open(data)) return NULL;
    for (unsigned i = 0; i < VV_FORMATS && !out; ++i) {
        *format = vv_formats[i];
        out = with(known(*format), *format == VV_FORMAT_BMP ? bitmap :
            *format == VV_FORMAT_SVG ? text : whole, bytes);
    }
    CloseClipboard();
    return out;
}
#else
typedef int vivid_board_win_unused;
#endif
