#include "../internal.h"

static void quoted(FILE *file, const char *str) {
    fputc('"', file);
    if (str) for (const unsigned char *p = (const unsigned char *)str; *p; ++p) {
        if (*p == '"' || *p == '\\') fputc('\\', file);
        if (*p < 32) fprintf(file, "\\u%04x", *p);
        else fputc(*p, file);
    }
    fputc('"', file);
}

static const char *role(VividRole role) {
    static const char *const names[] = {
        "group", "label", "button", "toggle", "slider", "textbox", "scroll", "image", "checkbox",
        "radio", "link", "tab", "tablist", "menu", "menuitem", "list", "listitem", "table", "row",
        "cell", "tree", "treeitem", "dialog", "alert", "progress", "heading", "separator", "tooltip",
        "combobox", "canvas"
    };
    _Static_assert(sizeof(names) / sizeof(*names) == VV_ROLES, "name every role");
    return (unsigned)role < VV_ROLES ? names[role] : names[0];
}

/* A secret comes as nothing until it is on show. */
static const char *value(const VividNode *d) {
    if (!d->editor) return d->text;
    return vv_editor_masked(d->editor) ? "" : vivid_editor_text(d->editor);
}

static bool toggles(VividRole role) {
    return role == VV_TOGGLE || role == VV_CHECKBOX || role == VV_RADIO || role == VV_TAB_ITEM;
}

static void tree(const Vivid *ui, VividId id, FILE *file) {
    const VvNode *n = &ui->nodes[id];
    const VividNode *d = &n->desc;
    fputs("{\"role\":", file); quoted(file, role(d->role));
    fputs(",\"key\":", file); quoted(file, d->key);
    fputs(",\"label\":", file); quoted(file, d->label ? d->label : d->editor ? NULL : d->text);
    fprintf(file, ",\"bounds\":[%.2f,%.2f,%.2f,%.2f],\"visible\":%s",
            n->rect.x, n->rect.y, n->rect.w, n->rect.h,
            n->clip.w > 0 && n->clip.h > 0 && !d->hidden ? "true" : "false");
    if (d->action || d->handler || d->focusable)
        fprintf(file, ",\"disabled\":%s,\"focused\":%s", d->disabled ? "true" : "false",
                n->key && n->key == ui->focus ? "true" : "false");
    if (toggles(d->role)) fprintf(file, ",\"checked\":%s", d->checked ? "true" : "false");
    if (d->role == VV_SLIDER) fprintf(file, ",\"value\":%.3f", d->value);
    if (d->role == VV_PROGRESS) fprintf(file, ",\"value\":%.3f", d->progress);
    if (d->role == VV_TEXTBOX || d->role == VV_COMBOBOX) {
        fputs(",\"value\":", file);
        quoted(file, value(d));
    }
    if (d->layer > 0) fprintf(file, ",\"layer\":%d", d->layer);
    fputs(",\"children\":[", file);
    for (VividId child = n->first; child; child = ui->nodes[child].next) {
        if (child != n->first) fputc(',', file);
        tree(ui, child, file);
    }
    fputs("]}", file);
}

bool vivid_tree(const Vivid *ui, FILE *file) {
    if (!ui || !file || !ui->frame) return false;
    tree(ui, 0, file);
    fputc('\n', file);
    return !ferror(file);
}

static void big(uint8_t *dest, uint32_t v) {
    for (unsigned i = 0; i < 4; ++i) dest[i] = (uint8_t)(v >> (24 - i * 8));
}

static uint32_t crc(uint32_t c, const void *data, size_t n, const uint32_t table[256]) {
    const uint8_t *p = data;
    while (n--) c = table[(c ^ *p++) & 255] ^ (c >> 8);
    return c;
}

static bool chunk(FILE *file, const char type[4], const uint8_t *data, uint32_t n,
                  const uint32_t table[256]) {
    uint8_t word[4];
    big(word, n);
    if (fwrite(word, 1, 4, file) != 4 || fwrite(type, 1, 4, file) != 4 ||
        (n && fwrite(data, 1, n, file) != n)) return false;
    big(word, ~crc(crc(UINT32_MAX, type, 4, table), data, n, table));
    return fwrite(word, 1, 4, file) == 4;
}

static bool encode(FILE *file, const uint8_t *pixels, unsigned w, unsigned h) {
    const uint8_t signature[] = {137, 'P', 'N', 'G', 13, 10, 26, 10};
    uint8_t header[13] = {[8] = 8, [9] = 6};
    uint32_t table[256];
    for (unsigned i = 0; i < 256; ++i) {
        uint32_t c = i;
        for (unsigned b = 0; b < 8; ++b) c = (c >> 1) ^ ((c & 1) ? UINT32_C(0xedb88320) : 0);
        table[i] = c;
    }
    big(header, w); big(header + 4, h);
    if (fwrite(signature, 1, 8, file) != 8 || !chunk(file, "IHDR", header, 13, table)) return false;
    const uint8_t zlib[] = {0x78, 0x01};
    if (!chunk(file, "IDAT", zlib, 2, table)) return false;
    uint8_t block[5 + 1 + 4 * 4096];
    const unsigned stride = w * 4, n = stride + 1;
    uint32_t a = 1, b = 0;
    block[1] = (uint8_t)n; block[2] = (uint8_t)(n >> 8);
    block[3] = (uint8_t)~n; block[4] = (uint8_t)(~n >> 8); block[5] = 0;
    for (unsigned y = 0; y < h; ++y) {
        block[0] = y + 1 == h;
        memcpy(block + 6, pixels + (size_t)y * stride, stride);
        for (unsigned x = 0; x < n; ++x) { a = (a + block[5 + x]) % 65521; b = (b + a) % 65521; }
        if (!chunk(file, "IDAT", block, n + 5, table)) return false;
    }
    uint8_t sum[4];
    big(sum, (b << 16) | a);
    return chunk(file, "IDAT", sum, 4, table) && chunk(file, "IEND", NULL, 0, table);
}

bool vivid_png(const Vivid *ui, const char *path) {
    if (!ui || !path || !ui->frame || ui->width * ui->scale > 4096 ||
        ui->height * ui->scale > 4096 || ui->width * ui->scale < 1 || ui->height * ui->scale < 1)
        return false;
    const unsigned w = (unsigned)roundf(ui->width * ui->scale);
    const unsigned h = (unsigned)roundf(ui->height * ui->scale);
    uint8_t *pixels = malloc((size_t)w * h * 4);
    if (!pixels) return false;
    vv_raster(ui, pixels, w, h);
    FILE *file = fopen(path, "wb");
    bool ok = file && encode(file, pixels, w, h);
    if (file && fclose(file)) ok = false;
    free(pixels);
    return ok;
}
