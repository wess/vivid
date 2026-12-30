#if defined(_WIN32)
#include "font.h"

static bool pixels(VvFonts *f, RECT b) {
    const LONG w = b.right - b.left, h = b.bottom - b.top;
    if (w <= 0 || h <= 0 || w > 2 * VV_GLYPH_SIDE || h > 2 * VV_GLYPH_SIDE ||
            !vv_reserve((void **)&f->pixels, &f->pixel_capacity,
            (size_t)w * (size_t)h * 4, 1, UINT32_MAX / 2)) return false;
    memset(f->pixels, 0, (size_t)w * (size_t)h * 4);
    return true;
}

static uint8_t channel(float v) { return (uint8_t)(vv_clamp(v, 0, 1) * 255 + 0.5f); }

static bool blend(VvFonts *f, IDWriteGlyphRunAnalysis *analysis, RECT all, DWRITE_COLOR_F color) {
    RECT b;
    if (!win_bounds(analysis, &b)) return true;
    const size_t w = (size_t)(b.right - b.left), h = (size_t)(b.bottom - b.top),
        stride = (size_t)(all.right - all.left);
    if (!vv_reserve((void **)&f->layer, &f->layer_capacity, w * h, 1, UINT32_MAX / 2) ||
        FAILED(IDWriteGlyphRunAnalysis_CreateAlphaTexture(analysis, DWRITE_TEXTURE_ALIASED_1x1, &b, f->layer,
                                                          (UINT32)(w * h)))) return false;
    for (size_t y = 0; y < h; ++y) {
        uint8_t *to = f->pixels + (((size_t)(b.top - all.top) + y) * stride + (size_t)(b.left - all.left)) *
            4;
        for (size_t x = 0; x < w; ++x, to += 4) {
            const float a = (float)f->layer[y * w + x] / 255 * color.a, under = 1 - a;
            to[0] = channel(color.r * a + (float)to[0] / 255 * under);
            to[1] = channel(color.g * a + (float)to[1] / 255 * under);
            to[2] = channel(color.b * a + (float)to[2] / 255 * under);
            to[3] = channel(a + (float)to[3] / 255 * under);
        }
    }
    return true;
}

static IDWriteColorGlyphRunEnumerator *layers(VvFonts *f, const DWRITE_GLYPH_RUN *run, float shift) {
    IDWriteColorGlyphRunEnumerator *out = NULL;
    const HRESULT hr = IDWriteFactory2_TranslateColorGlyphRun((IDWriteFactory2 *)f->factory, shift, 0, run,
        NULL, DWRITE_MEASURING_MODE_NATURAL, NULL, 0, &out);
    return SUCCEEDED(hr) ? out : NULL;
}

static bool pass(VvFonts *f, const DWRITE_GLYPH_RUN *run, float shift, RECT *all, bool paint) {
    IDWriteColorGlyphRunEnumerator *list = layers(f, run, shift);
    BOOL more = FALSE;
    bool ok = list != NULL;
    while (ok && SUCCEEDED(IDWriteColorGlyphRunEnumerator_MoveNext(list, &more)) && more) {
        const DWRITE_COLOR_GLYPH_RUN *layer = NULL;
        ok = SUCCEEDED(IDWriteColorGlyphRunEnumerator_GetCurrentRun(list, &layer)) && layer;
        IDWriteGlyphRunAnalysis *analysis = ok ? win_analyze(f, &layer->glyphRun, layer->baselineOriginX,
                                                             layer->baselineOriginY) : NULL;
        RECT b;
        if (!analysis) { ok = false; break; }
        const DWRITE_COLOR_F white = {.r = 1, .g = 1, .b = 1, .a = 1};
        if (paint) ok = blend(f, analysis, *all, layer->paletteIndex == 0xffff ? white : layer->runColor);
        else if (win_bounds(analysis, &b)) UnionRect(all, all, &b);
        IDWriteGlyphRunAnalysis_Release(analysis);
    }
    RELEASE(IDWriteColorGlyphRunEnumerator, list);
    return ok;
}

static void shrink(uint8_t *to, unsigned w, unsigned h, const VvDecoded *d) {
    for (unsigned y = 0; y < h; ++y) {
        const unsigned top = (unsigned)((uint64_t)y * d->height / h),
            low = (unsigned)((uint64_t)(y + 1) * d->height / h);
        for (unsigned x = 0; x < w; ++x, to += 4) {
            const unsigned left = (unsigned)((uint64_t)x * d->width / w),
                right = (unsigned)((uint64_t)(x + 1) * d->width / w);
            uint64_t sum[4] = {0}, count = 0;
            for (unsigned v = top; v < (low > top ? low : top + 1); ++v)
                for (unsigned u = left; u < (right > left ? right : left + 1); ++u, ++count) {
                    const uint8_t *p = d->rgba + ((size_t)v * d->width + u) * 4;
                    for (unsigned c = 0; c < 3; ++c) sum[c] += (uint64_t)p[c] * p[3];
                    sum[3] += p[3];
                }
            for (unsigned c = 0; c < 3; ++c) to[c] = (uint8_t)((sum[c] / 255 + count / 2) / count);
            to[3] = (uint8_t)((sum[3] + count / 2) / count);
        }
    }
}

static bool picture(VvFonts *f, const WinFace *face, UINT16 glyph, VvBitmap *out) {
    DWRITE_GLYPH_IMAGE_FORMATS formats = DWRITE_GLYPH_IMAGE_FORMATS_NONE;
    DWRITE_GLYPH_IMAGE_DATA data;
    void *context = NULL;
    if (!face->images ||
            FAILED(IDWriteFontFace4_GetGlyphImageFormats_(face->images, glyph, 0, UINT32_MAX, &formats)) ||
            !(formats & DWRITE_GLYPH_IMAGE_FORMATS_PNG) ||
            FAILED(IDWriteFontFace4_GetGlyphImageData(face->images, glyph, (UINT32)ceilf(face->pixels),
            DWRITE_GLYPH_IMAGE_FORMATS_PNG, &data, &context))) return false;
    VvDecoded d = {0};
    bool ok = data.imageData && data.pixelsPerEm && vv_decode(data.imageData, data.imageDataSize, 1, &d);
    if (ok) {
        const float scale = face->pixels / (float)data.pixelsPerEm;
        const LONG w = (LONG)ceilf((float)d.width * scale), h = (LONG)ceilf((float)d.height * scale);
        ok = pixels(f, (RECT){0, 0, w, h});
        if (ok) {
            shrink(f->pixels, (unsigned)w, (unsigned)h, &d);
            *out = (VvBitmap){(int)roundf((float)-data.horizontalLeftOrigin.x * scale),
                (int)roundf((float)-data.horizontalLeftOrigin.y * scale), (int)w, (int)h, true, f->pixels};
        }
    }
    free(d.rgba);
    free(d.delays);
    if (context) IDWriteFontFace4_ReleaseGlyphImageData(face->images, context);
    return ok;
}

bool win_emoji(VvFonts *f, const WinFace *face, uint32_t glyph, float shift, VvBitmap *out) {
    const UINT16 index = (UINT16)glyph;
    const FLOAT advance = 0;
    const DWRITE_GLYPH_OFFSET offset = {0, 0};
    const DWRITE_GLYPH_RUN run = {face->face, face->pixels, 1, &index, &advance, &offset, FALSE, 0};
    RECT all = {0, 0, 0, 0};
    if (!pass(f, &run, shift, &all, false)) return picture(f, face, index, out);
    if (IsRectEmpty(&all)) return false;
    if (!pixels(f, all) || !pass(f, &run, shift, &all, true)) return false;
    *out = (VvBitmap){(int)all.left, (int)all.top, (int)(all.right - all.left),
        (int)(all.bottom - all.top), true, f->pixels};
    return true;
}

bool win_colored(VvFonts *f, const WinFace *face, uint32_t glyph) {
    const UINT16 index = (UINT16)glyph;
    const FLOAT advance = 0;
    const DWRITE_GLYPH_OFFSET offset = {0, 0};
    const DWRITE_GLYPH_RUN run = {face->face, face->pixels, 1, &index, &advance, &offset, FALSE, 0};
    DWRITE_GLYPH_IMAGE_FORMATS formats = DWRITE_GLYPH_IMAGE_FORMATS_NONE;
    IDWriteColorGlyphRunEnumerator *list = face->color ? layers(f, &run, 0) : NULL;
    const bool layered = list != NULL;
    RELEASE(IDWriteColorGlyphRunEnumerator, list);
    return layered ||
        (face->images &&
        SUCCEEDED(IDWriteFontFace4_GetGlyphImageFormats_(face->images, index, 0, UINT32_MAX, &formats)) &&
        (formats & DWRITE_GLYPH_IMAGE_FORMATS_PNG));
}
#else
typedef int vivid_emoji_win_unused;
#endif
