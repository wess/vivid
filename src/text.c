#include "internal.h"

uint32_t vv_utf8(const char **text) {
    const unsigned char *s = (const unsigned char *)*text;
    uint32_t c = *s++;
    if (c < 0x80) { *text = (const char *)s; return c; }
    const unsigned steps = c >= 0xc2 && c <= 0xdf ? 1 :
                           c >= 0xe0 && c <= 0xef ? 2 :
                           c >= 0xf0 && c <= 0xf4 ? 3 : 0;
    if (!steps) { *text = (const char *)s; return 0xfffd; }
    c &= (1u << (6 - steps)) - 1;
    for (unsigned i = 0; i < steps; ++i) {
        if ((*s & 0xc0) != 0x80) { *text = (const char *)s; return 0xfffd; }
        c = (c << 6) | (*s++ & 63);
    }
    *text = (const char *)s;
    const uint32_t minimum[] = {0, 0x80, 0x800, 0x10000};
    return c < minimum[steps] || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff) ? 0xfffd : c;
}

static VividRect allocate(Vivid *ui, unsigned w, unsigned h) {
    if (!w || !h || w > VV_ATLAS - 2 || h > VV_ATLAS - 2) return (VividRect){0};
    unsigned x = ui->atlas_x, y = ui->atlas_y, row = ui->atlas_row;
    if (x + w + 2 > VV_ATLAS) { x = 0; y += row; row = 0; }
    if (y + h + 2 > VV_ATLAS) {
        ui->atlas_full = ui->overflow = true;
        return (VividRect){0};
    }
    ui->atlas_x = x + w + 2;
    ui->atlas_y = y;
    ui->atlas_row = row > h + 2 ? row : h + 2;
    ui->atlas_revision++;
    for (unsigned i = y; i < y + h + 2; ++i) ui->atlas_rows[i] = ui->atlas_revision;
    return (VividRect){(float)(x + 1), (float)(y + 1), (float)w, (float)h};
}

static VividRect normalized(VividRect rect) {
    return (VividRect){rect.x / VV_ATLAS, rect.y / VV_ATLAS,
                       rect.w / VV_ATLAS, rect.h / VV_ATLAS};
}

void vv_atlas_reset(Vivid *ui) {
    ui->glyph_count = ui->image_count = 0;
    ui->atlas_x = ui->atlas_y = ui->atlas_row = 0;
    ui->atlas_full = false;
    ui->atlas_generation++;
    ui->atlas_revision++;
    for (unsigned i = 0; i < VV_ATLAS; ++i) ui->atlas_rows[i] = ui->atlas_revision;
    memset(ui->atlas, 0, VV_ATLAS_BYTES);
    memset(ui->glyphs, 0, sizeof(ui->glyphs));
}

unsigned vv_atlas_rows(const Vivid *ui, uint64_t revision, unsigned *first) {
    *first = 0;
    if (!revision) return VV_ATLAS;
    unsigned y = 0, end = VV_ATLAS;
    while (y < end && ui->atlas_rows[y] <= revision) y++;
    while (end > y && ui->atlas_rows[end - 1] <= revision) end--;
    *first = y;
    return end - y;
}

VividImage vivid_image(Vivid *ui, VividKey key, unsigned width, unsigned height,
                       const uint8_t *rgba, size_t stride) {
    if (!ui || !ui->building || !key) return (VividImage){0};
    for (unsigned i = 0; i < ui->image_count; ++i)
        if (ui->images[i].key == key) return (VividImage){i + 1, ui->atlas_generation};
    if (!rgba && !width && !height) return (VividImage){0};
    if (!rgba || !width || !height || width > VV_ATLAS - 2 || height > VV_ATLAS - 2 ||
        stride < width * 4u || stride > SIZE_MAX / height || ui->image_count == VV_IMAGES) {
        ui->overflow = true;
        return (VividImage){0};
    }
    VividRect rect = allocate(ui, width, height);
    if (!rect.w) return (VividImage){0};
    const size_t x = (size_t)rect.x, y = (size_t)rect.y;
    for (unsigned row = 0; row < height + 2; ++row) {
        unsigned source = row == 0 ? 0 : row > height ? height - 1 : row - 1;
        const uint8_t *src = rgba + source * stride;
        uint8_t *dst = ui->atlas + ((y + row - 1) * VV_ATLAS + x - 1) * 4;
        memcpy(dst, src, 4);
        memcpy(dst + 4, src, width * 4u);
        memcpy(dst + (width + 1) * 4u, src + (width - 1) * 4u, 4);
    }
    ui->images[ui->image_count++] = (VvImage){key, normalized(rect)};
    return (VividImage){ui->image_count, ui->atlas_generation};
}

static unsigned pixels(const Vivid *ui, float size) {
    return (unsigned)roundf(vv_clamp(size * ui->scale, 4, VV_GLYPH_SIDE / 2));
}

static VvGlyph glyph(Vivid *ui, uint32_t codepoint, unsigned size, bool bold) {
    const uint64_t key = ((uint64_t)codepoint << 9) | ((uint64_t)size << 1) | (unsigned)bold;
    const unsigned start = (unsigned)((key ^ (key >> 11)) * UINT64_C(2654435761) >> 16);
    VvGlyph *slot = NULL;
    for (unsigned probe = 0; probe < VV_GLYPHS; ++probe) {
        slot = &ui->glyphs[(start + probe) % VV_GLYPHS];
        if (slot->key == key) return *slot;
        if (!slot->key) break;
    }
    if (slot->key) { ui->overflow = true; return (VvGlyph){0}; }
    uint8_t mask[VV_GLYPH_SIDE * VV_GLYPH_SIDE];
    VvGlyph g = {.key = key};
    if (!vv_font_glyph(ui->font, codepoint, size, bold, &g.metrics, mask))
        vv_font_glyph(ui->font, 0xfffd, size, bold, &g.metrics, mask);
    if (g.metrics.width > 0 && g.metrics.height > 0) {
        VividRect rect = allocate(ui, (unsigned)g.metrics.width, (unsigned)g.metrics.height);
        if (rect.w) {
            const unsigned x = (unsigned)rect.x, y = (unsigned)rect.y;
            for (int row = -1; row <= g.metrics.height; ++row) {
                uint8_t *dst = ui->atlas + (((size_t)((int)y + row) * VV_ATLAS) + x - 1) * 4;
                for (int col = -1; col <= g.metrics.width; ++col) {
                    const bool inside = row >= 0 && col >= 0 &&
                                        row < g.metrics.height && col < g.metrics.width;
                    *dst++ = 255; *dst++ = 255; *dst++ = 255;
                    *dst++ = inside ? mask[row * g.metrics.width + col] : 0;
                }
            }
            g.uv = normalized(rect);
        }
    }
    *slot = g;
    ui->glyph_count++;
    return g;
}

float vv_text_width(Vivid *ui, const char *text, float size, bool bold) {
    const unsigned px = pixels(ui, size);
    float widest = 0, line = 0;
    while (*text) {
        uint32_t c = vv_utf8(&text);
        if (c == '\n') { widest = fmaxf(widest, line); line = 0; }
        else line += glyph(ui, c, px, bold).metrics.advance;
    }
    return fmaxf(widest, line) / ui->scale;
}

void vv_text_paint(Vivid *ui, const VvNode *node) {
    const VividNode d = node->desc;
    const unsigned px = pixels(ui, d.font_size > 0 ? d.font_size : 14);
    const float size = d.font_size > 0 ? d.font_size : 14;
    const float baseline = vv_font_baseline(ui->font, px, d.bold) / ui->scale;
    float start = node->rect.x + d.padding;
    float y = node->rect.y + d.padding + baseline;
    if (d.role == VV_BUTTON || d.role == VV_TEXTBOX)
        y += fmaxf(0, (node->rect.h - 2 * d.padding - size * 1.25f) * 0.5f);
    const bool caret = d.role == VV_TEXTBOX && node->key && ui->focus == node->key;
    float caret_x = start;
    if (caret) {
        for (const char *p = d.text; *p && (size_t)(p - d.text) < d.caret_bytes;) {
            const uint32_t c = vv_utf8(&p);
            caret_x += glyph(ui, c, px, d.bold).metrics.advance / ui->scale;
        }
        const float shift = fmaxf(0, caret_x - (node->rect.x + node->rect.w - d.padding));
        caret_x -= shift;
        start -= shift;
    }
    float x = start;
    VividRect clip = node->clip;
    if (d.role == VV_TEXTBOX)
        clip = vv_intersect(clip, (VividRect){node->rect.x + d.padding, node->rect.y,
            fmaxf(0, node->rect.w - 2 * d.padding), node->rect.h});
    for (const char *p = d.text; *p;) {
        const uint32_t c = vv_utf8(&p);
        if (c == '\n') { x = start; y += size * 1.25f; continue; }
        const VvGlyph g = glyph(ui, c, px, d.bold);
        if (g.uv.w) {
            VividRect r = {x + (float)g.metrics.x / ui->scale, y + (float)g.metrics.y / ui->scale,
                           (float)g.metrics.width / ui->scale, (float)g.metrics.height / ui->scale};
            vv_instance(ui, (VvInstance){.rect = r, .clip = clip, .top = d.ink,
                                         .bottom = d.ink, .shape = {0, 0, 0, 1}, .uv = g.uv});
        }
        x += g.metrics.advance / ui->scale;
    }
    if (caret) vv_instance(ui, (VvInstance){
        .rect = {caret_x, y - baseline + 1, 1 / ui->scale, size},
        .clip = node->clip, .top = d.ink, .bottom = d.ink});
}
