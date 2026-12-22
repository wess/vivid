#include "internal.h"

static void quoted(FILE *file, const char *str) {
    fputc('"', file);
    if (str) for (const unsigned char *p = (const unsigned char *)str; *p; ++p) {
        if (*p == '"' || *p == '\\') fputc('\\', file);
        if (*p < 32) fprintf(file, "\\u%04x", *p);
        else fputc(*p, file);
    }
    fputc('"', file);
}

static void tree(const Vivid *ui, VividId id, FILE *file) {
    static const char *const roles[] = {
        "group", "label", "button", "toggle", "slider", "textbox", "scroll", "image"
    };
    const VvNode *n = &ui->nodes[id];
    const VividNode d = n->desc;
    fprintf(file, "{\"role\":");
    quoted(file, (unsigned)d.role < sizeof(roles) / sizeof(*roles) ? roles[d.role] : roles[0]);
    fputs(",\"key\":", file); quoted(file, d.key);
    fputs(",\"label\":", file); quoted(file, d.label ? d.label : d.text);
    fprintf(file, ",\"bounds\":[%.2f,%.2f,%.2f,%.2f],\"visible\":%s",
            n->rect.x, n->rect.y, n->rect.w, n->rect.h,
            n->clip.w > 0 && n->clip.h > 0 ? "true" : "false");
    if (d.action) fprintf(file, ",\"disabled\":%s,\"focused\":%s",
                          d.disabled ? "true" : "false", n->key == ui->focus ? "true" : "false");
    if (d.role == VV_TOGGLE) fprintf(file, ",\"checked\":%s", d.checked ? "true" : "false");
    if (d.role == VV_SLIDER) fprintf(file, ",\"value\":%.3f", d.value);
    if (d.role == VV_TEXTBOX) { fputs(",\"value\":", file); quoted(file, d.text); }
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

static VividColor lerp(VividColor a, VividColor b, float t) {
    return (VividColor){a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
                        a.b + (b.b - a.b) * t, a.a + (b.a - a.a) * t};
}

static VividColor texel(const Vivid *ui, unsigned x, unsigned y) {
    const uint8_t *p = ui->atlas + ((size_t)y * VV_ATLAS + x) * 4;
    return (VividColor){p[0] / 255.0f, p[1] / 255.0f, p[2] / 255.0f, p[3] / 255.0f};
}

static VividColor sample(const Vivid *ui, float x, float y) {
    x = vv_clamp(x * VV_ATLAS - 0.5f, 0, VV_ATLAS - 1.01f);
    y = vv_clamp(y * VV_ATLAS - 0.5f, 0, VV_ATLAS - 1.01f);
    unsigned ix = (unsigned)x, iy = (unsigned)y;
    return lerp(lerp(texel(ui, ix, iy), texel(ui, ix + 1, iy), x - (float)ix),
                lerp(texel(ui, ix, iy + 1), texel(ui, ix + 1, iy + 1), x - (float)ix), y - (float)iy);
}

static uint8_t byte(float v) { return (uint8_t)(vv_clamp(v, 0, 1) * 255 + 0.5f); }

static void raster(const Vivid *ui, uint8_t *data, unsigned w, unsigned h) {
    uint8_t clear[4] = {byte(ui->app.clear.r), byte(ui->app.clear.g), byte(ui->app.clear.b), 255};
    for (size_t i = 0; i < (size_t)w * h; ++i) memcpy(data + i * 4, clear, 4);
    for (unsigned i = 0; i < ui->instance_count; ++i) {
        const VvInstance in = ui->instances[i];
        const VividRect r = in.rect;
        const float blur = in.shape[2], scale = ui->scale;
        const VividRect bounds = vv_intersect(in.clip, (VividRect){r.x - blur, r.y - blur,
                                                                  r.w + 2 * blur, r.h + 2 * blur});
        const unsigned left = (unsigned)vv_clamp(floorf(bounds.x * scale), 0, (float)w);
        const unsigned top = (unsigned)vv_clamp(floorf(bounds.y * scale), 0, (float)h);
        const unsigned right = (unsigned)vv_clamp(ceilf((bounds.x + bounds.w) * scale), 0, (float)w);
        const unsigned bottom = (unsigned)vv_clamp(ceilf((bounds.y + bounds.h) * scale), 0, (float)h);
        const float halfw = r.w * 0.5f, halfh = r.h * 0.5f;
        const float radius = vv_clamp(in.shape[0], 0, fminf(halfw, halfh));
        for (unsigned y = top; y < bottom; ++y) for (unsigned x = left; x < right; ++x) {
            const float px = ((float)x + 0.5f) / scale, py = ((float)y + 0.5f) / scale;
            if (!vv_inside(in.clip, px, py)) continue;
            const float u = (px - r.x) / r.w, v = (py - r.y) / r.h;
            VividColor color = lerp(in.top, in.bottom, vv_clamp(v, 0, 1));
            if (radius > 0 || in.shape[1] > 0 || blur > 0) {
                const float dx = fabsf(px - r.x - halfw) - halfw + radius;
                const float dy = fabsf(py - r.y - halfh) - halfh + radius;
                const float ax = fmaxf(dx, 0), ay = fmaxf(dy, 0);
                const float dist = sqrtf(ax * ax + ay * ay) + fminf(fmaxf(dx, dy), 0) - radius;
                if (in.shape[1] > 0)
                    color = lerp(in.stroke, color, vv_clamp(0.5f - (dist + in.shape[1]) * scale, 0, 1));
                float fade = blur > 0 ? vv_clamp(1 - dist / blur, 0, 1) :
                                       vv_clamp(0.5f - dist * scale, 0, 1);
                color.a *= blur > 0 ? fade * fade : fade;
            }
            if (in.shape[3]) {
                VividColor t = sample(ui, in.uv.x + u * in.uv.w, in.uv.y + v * in.uv.h);
                color = (VividColor){color.r * t.r, color.g * t.g, color.b * t.b, color.a * t.a};
            }
            uint8_t *dst = data + ((size_t)y * w + x) * 4;
            const float opacity = vv_clamp(color.a, 0, 1);
            dst[0] = byte(dst[0] / 255.0f + (color.r - dst[0] / 255.0f) * opacity);
            dst[1] = byte(dst[1] / 255.0f + (color.g - dst[1] / 255.0f) * opacity);
            dst[2] = byte(dst[2] / 255.0f + (color.b - dst[2] / 255.0f) * opacity);
        }
    }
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
    raster(ui, pixels, w, h);
    FILE *file = fopen(path, "wb");
    bool ok = file && encode(file, pixels, w, h);
    if (file && fclose(file)) ok = false;
    free(pixels);
    return ok;
}
