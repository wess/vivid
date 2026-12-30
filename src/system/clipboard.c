#include "../internal.h"

enum { MARK = sizeof(uint64_t), MOST_METADATA = VV_METADATA_BYTES - MARK };

const VividFormat vv_formats[VV_FORMATS] = {
    VV_FORMAT_SVG, VV_FORMAT_GIF, VV_FORMAT_PNG, VV_FORMAT_WEBP, VV_FORMAT_TIFF,
    VV_FORMAT_JPEG, VV_FORMAT_BMP,
};

char *vv_keep(Vivid *ui, char *text) {
    if (!text) return NULL;
    const size_t bytes = strlen(text);
    char *copy = vv_string(&ui->arena, text, bytes);
    if (ui->arena.secret) vivid_erase(text, bytes);
    free(text);
    return copy;
}

bool vivid_clipboard_set(Vivid *ui, const char *text) {
    return ui && text && ui->hub->host->clipboard_set && ui->hub->host->clipboard_set(ui->hub->host_data,
        text, false);
}

bool vivid_clipboard_set_secret(Vivid *ui, const char *text) {
    if (!ui || !ui->hub->host->clipboard_set_secret) return vivid_clipboard_set(ui, text);
    return text && ui->hub->host->clipboard_set_secret(ui->hub->host_data, text);
}

static const char *read(Vivid *ui, bool primary) {
    return ui && ui->hub->host->clipboard ? vv_keep(ui,
        ui->hub->host->clipboard(ui->hub->host_data, primary)) : NULL;
}

const char *vivid_clipboard(Vivid *ui) { return read(ui, false); }
const char *vivid_selection(Vivid *ui) { return read(ui, true); }

bool vivid_selection_set(Vivid *ui, const char *text) {
    return ui && text && ui->hub->host->clipboard_set && ui->hub->host->clipboard_set(ui->hub->host_data,
        text, true);
}

const char *vv_pasted(Vivid *ui, const VividEditor *editor, bool primary) {
    ui->arena.secret |= vv_editor_secret(editor);
    return read(ui, primary);
}

/* Windows changes the ends of lines, so they don't count. */
static uint64_t mark(const char *text) {
    uint64_t hash = UINT64_C(0xcbf29ce484222325);
    for (; *text; ++text)
        if (*text != '\r' || text[1] != '\n') hash = (hash ^ (uint8_t)*text) * UINT64_C(0x100000001b3);
    return hash;
}

bool vivid_clipboard_set_with(Vivid *ui, const char *text, const char *metadata) {
    if (!metadata) return vivid_clipboard_set(ui, text);
    const size_t n = strlen(metadata);
    if (!ui || !text || !ui->hub->host->clipboard_set_with || n > MOST_METADATA) return false;
    uint8_t *all = malloc(MARK + n);
    if (!all) return false;
    const uint64_t about = mark(text);
    memcpy(all, &about, MARK);
    memcpy(all + MARK, metadata, n);
    const bool ok = ui->hub->host->clipboard_set_with(ui->hub->host_data, text, all, MARK + n);
    free(all);
    return ok;
}

static bool plain(const char *text, size_t bytes) {
    if (memchr(text, 0, bytes)) return false;
    for (const char *p = text, *from = text; *p; from = p)
        if (vv_utf8(&p) == 0xfffd && strncmp(from, "\xef\xbf\xbd", 3)) return false;
    return true;
}

const char *vivid_clipboard_metadata(Vivid *ui, const char *text) {
    if (!ui || !text || !ui->hub->host->clipboard_metadata) return NULL;
    size_t bytes = 0;
    uint8_t *all = ui->hub->host->clipboard_metadata(ui->hub->host_data, &bytes);
    uint64_t about = 0;
    if (all && bytes >= MARK) memcpy(&about, all, MARK);
    const bool fits = all && bytes >= MARK && bytes - MARK <= MOST_METADATA && about == mark(text);
    char *out = fits ? vv_string(&ui->arena, (const char *)all + MARK, bytes - MARK) : NULL;
    free(all);
    return out && plain(out, bytes - MARK) ? out : NULL;
}

const char *vivid_clipboard_files(Vivid *ui) {
    return ui && ui->hub->host->clipboard_files ? vv_keep(ui,
        ui->hub->host->clipboard_files(ui->hub->host_data)) : NULL;
}

bool vivid_clipboard_set_image(Vivid *ui, unsigned w, unsigned h, const uint8_t *rgba) {
    return ui && rgba && w && h && w <= VV_IMAGE_SIDE && h <= VV_IMAGE_SIDE &&
        ui->hub->host->clipboard_set_image && ui->hub->host->clipboard_set_image(ui->hub->host_data, w, h,
        rgba);
}

VividImage vivid_clipboard_image(Vivid *ui, VividKey key) {
    VividImage image = {0};
    unsigned w = 0, h = 0;
    if (!ui || !ui->hub->host->clipboard_image) return image;
    uint8_t *rgba = ui->hub->host->clipboard_image(ui->hub->host_data, &w, &h);
    if (rgba) image = vivid_image_update(ui, key, w, h, rgba, (size_t)w * 4);
    free(rgba);
    return image;
}

bool vivid_clipboard_set_picture(Vivid *ui, VividFormat format, const void *data, size_t bytes) {
    return ui && data && bytes && bytes <= VV_PICTURE_BYTES && (unsigned)format <= VV_FORMAT_TIFF &&
        ui->hub->host->clipboard_set_picture && ui->hub->host->clipboard_set_picture(ui->hub->host_data,
        format, data, bytes);
}

const void *vivid_clipboard_picture(Vivid *ui, VividFormat *format, size_t *bytes) {
    size_t n = 0;
    VividFormat kind = VV_FORMAT_PNG;
    if (bytes) *bytes = 0;
    if (!ui || !ui->hub->host->clipboard_picture) return NULL;
    void *data = ui->hub->host->clipboard_picture(ui->hub->host_data, &kind, &n);
    const void *out = data && n && n <= VV_PICTURE_BYTES ? vv_string(&ui->arena, data, n) : NULL;
    free(data);
    if (out && format) *format = kind;
    if (out && bytes) *bytes = n;
    return out;
}
