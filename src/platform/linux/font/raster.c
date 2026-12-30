#if defined(__linux__)
#include "font.h"
#include "../../../paint/path.h"

#include FT_OUTLINE_H

static uint8_t *reserve(VvFonts *f, size_t bytes) {
    if (bytes > f->pixel_capacity) {
        uint8_t *pixels = realloc(f->pixels, bytes);
        if (!pixels) return NULL;
        f->pixels = pixels;
        f->pixel_capacity = bytes;
    }
    return f->pixels;
}

static const uint8_t *row(const FT_Bitmap *b, unsigned y) {
    return b->pitch >= 0 ? b->buffer + (size_t)y * (size_t)b->pitch : b->buffer +
        (size_t)(b->rows - 1 - y) * (size_t)-b->pitch;
}

static bool mask(const FT_Bitmap *b, uint8_t *to) {
    if (b->pixel_mode != FT_PIXEL_MODE_GRAY && b->pixel_mode != FT_PIXEL_MODE_MONO) return false;
    for (unsigned y = 0; y < b->rows; ++y, to += b->width) {
        const uint8_t *from = row(b, y);
        if (b->pixel_mode == FT_PIXEL_MODE_GRAY) { memcpy(to, from, b->width); continue; }
        for (unsigned x = 0; x < b->width; ++x) to[x] = from[x >> 3] >> (7 - (x & 7)) & 1 ? 255 : 0;
    }
    return true;
}

static float overlap(unsigned at, float from, float to) {
    return vv_max(vv_min((float)at + 1, to) - vv_max((float)at, from), 0);
}

static void shrink(const FT_Bitmap *b, float left, float top, float ratio, unsigned w,
                   unsigned h, uint8_t *to) {
    for (unsigned y = 0; y < h; ++y) for (unsigned x = 0; x < w; ++x, to += 4) {
        const float x0 = vv_max(((float)x - left) / ratio, 0),
            x1 = vv_min(((float)x + 1 - left) / ratio, (float)b->width);
        const float y0 = vv_max(((float)y - top) / ratio, 0),
            y1 = vv_min(((float)y + 1 - top) / ratio, (float)b->rows);
        float sum[4] = {0};
        for (unsigned sy = (unsigned)y0; (float)sy < y1; ++sy) {
            const uint8_t *from = row(b, sy);
            const float high = overlap(sy, y0, y1);
            for (unsigned sx = (unsigned)x0; (float)sx < x1; ++sx) {
                const float part = high * overlap(sx, x0, x1);
                for (unsigned c = 0; c < 4; ++c) sum[c] += part * (float)from[sx * 4 + c];
            }
        }
        const float area = 1 / (ratio * ratio);
        const unsigned order[4] = {2, 1, 0, 3};
        for (unsigned c = 0; c < 4; ++c) to[c] = (uint8_t)vv_min(sum[order[c]] / area + 0.5f, 255);
    }
}

#define AT(p) (float)(p)->x / 64, (float)-(p)->y / 64
static void finish(VividPath *p) {
    if (p->verb_count && p->verbs[p->verb_count - 1] != VV_CLOSE_PATH) vivid_path_close(p);
}

static int start(const FT_Vector *to, void *path) {
    finish(path);
    vivid_path_move(path, AT(to));
    return 0;
}

static int line(const FT_Vector *to, void *path) { vivid_path_line(path, AT(to)); return 0; }

static int conic(const FT_Vector *c, const FT_Vector *to, void *path) {
    vivid_path_quad(path, AT(c), AT(to));
    return 0;
}

static int cubic(const FT_Vector *a, const FT_Vector *b, const FT_Vector *to, void *path) {
    vivid_path_cubic(path, AT(a), AT(b), AT(to));
    return 0;
}
#undef AT

static void adjust(const Face *face, FT_GlyphSlot g, unsigned quarter) {
    FT_Outline *o = &g->outline;
    if (face->synthetic.bold) {
        const FT_Pos strength = (FT_Pos)(face->px * 64 / 24);
        FT_Outline_Embolden(o, strength);
        FT_Outline_Translate(o, -strength / 2, -strength / 2);
    }
    if (face->synthetic.slanted) FT_Outline_Transform(o, &face->synthetic.slant);
    FT_Outline_Translate(o, (FT_Pos)(quarter * 16), 0);
}

bool vv_font_raster(VvFonts *f, unsigned id, uint32_t glyph, unsigned quarter, VvBitmap *out) {
    *out = (VvBitmap){0};
    if (id >= f->face_count) return false;
    const Face *face = &f->faces[id];
    const FT_Face ft = f->sources[face->source].face;
    const bool color = FT_HAS_COLOR(ft), scalable = FT_IS_SCALABLE(ft);
    const FT_Int32 flags = (color || !scalable ? FT_LOAD_COLOR : FT_LOAD_NO_BITMAP) |
                           (face->synthetic.unhinted || color ? FT_LOAD_NO_HINTING : FT_LOAD_TARGET_LIGHT);
    if (FT_Activate_Size(face->size) || FT_Load_Glyph(ft, glyph, flags)) return false;
    const FT_GlyphSlot g = ft->glyph;
    if (g->format == FT_GLYPH_FORMAT_OUTLINE) {
        FT_BBox box;
        FT_Outline_Get_CBox(&g->outline, &box);
        if ((box.xMax - box.xMin) / 64 > 2 * VV_GLYPH_SIDE || (box.yMax - box.yMin) / 64 > 2 * VV_GLYPH_SIDE)
            return false;
        adjust(face, g, quarter);
        if (FT_Render_Glyph(g, FT_RENDER_MODE_NORMAL)) return false;
    }
    const FT_Bitmap *b = &g->bitmap;
    if (!b->width || !b->rows) return true;
    if (b->width > 4096 || b->rows > 4096) return false;
    if (b->pixel_mode != FT_PIXEL_MODE_BGRA) {
        uint8_t *pixels = reserve(f, (size_t)b->width * b->rows);
        if (!pixels || !mask(b, pixels)) return false;
        *out = (VvBitmap){g->bitmap_left, -g->bitmap_top, (int)b->width, (int)b->rows, false, pixels};
        return true;
    }
    const float ratio = face->ratio, x = (float)g->bitmap_left * ratio + (float)quarter / 4,
        y = (float)-g->bitmap_top * ratio;
    const float left = floorf(x), top = floorf(y);
    const unsigned w = (unsigned)ceilf(x - left + (float)b->width * ratio),
        h = (unsigned)ceilf(y - top + (float)b->rows * ratio);
    if (!w || !h || w > 2 * VV_GLYPH_SIDE || h > 2 * VV_GLYPH_SIDE) return false;
    uint8_t *pixels = reserve(f, (size_t)w * h * 4);
    if (!pixels) return false;
    shrink(b, x - left, y - top, ratio, w, h, pixels);
    *out = (VvBitmap){(int)left, (int)top, (int)w, (int)h, true, pixels};
    return true;
}

bool vv_font_outline(VvFonts *f, unsigned id, uint32_t glyph, VividPath *path) {
    static const FT_Outline_Funcs calls = {start, line, conic, cubic, 0, 0};
    if (id >= f->face_count) return false;
    const Face *face = &f->faces[id];
    const FT_Face ft = f->sources[face->source].face;
    if (FT_HAS_COLOR(ft) || !FT_IS_SCALABLE(ft) || FT_Activate_Size(face->size) ||
        FT_Load_Glyph(ft, glyph, FT_LOAD_NO_BITMAP | FT_LOAD_NO_HINTING) ||
        ft->glyph->format != FT_GLYPH_FORMAT_OUTLINE) return false;
    adjust(face, ft->glyph, 0);
    FT_Outline_Decompose(&ft->glyph->outline, &calls, path);
    finish(path);
    return true;
}
#else
typedef int vivid_raster_linux_unused;
#endif
