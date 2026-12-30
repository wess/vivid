#if defined(_WIN32)
#include "font.h"

IDWriteGlyphRunAnalysis *win_analyze(VvFonts *f, const DWRITE_GLYPH_RUN *run, float x, float y) {
    IDWriteGlyphRunAnalysis *out = NULL;
    const HRESULT hr = IDWriteFactory2_CreateGlyphRunAnalysis((IDWriteFactory2 *)f->factory, run, NULL,
        DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC, DWRITE_MEASURING_MODE_NATURAL, DWRITE_GRID_FIT_MODE_DEFAULT,
        DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE, x, y, &out);
    return SUCCEEDED(hr) ? out : NULL;
}

bool win_bounds(IDWriteGlyphRunAnalysis *analysis, RECT *bounds) {
    return SUCCEEDED(IDWriteGlyphRunAnalysis_GetAlphaTextureBounds(analysis, DWRITE_TEXTURE_ALIASED_1x1,
        bounds)) && bounds->right > bounds->left && bounds->bottom > bounds->top;
}

bool vv_font_raster(VvFonts *f, unsigned id, uint32_t glyph, unsigned quarter, VvBitmap *out) {
    *out = (VvBitmap){0};
    if (id >= f->count) return false;
    const WinFace *face = &f->faces[id];
    const float shift = (float)quarter / 4;
    if (face->color && win_emoji(f, face, glyph, shift, out)) return true;
    const UINT16 index = (UINT16)glyph;
    const FLOAT advance = 0;
    const DWRITE_GLYPH_OFFSET offset = {0, 0};
    const DWRITE_GLYPH_RUN run = {face->face, face->pixels, 1, &index, &advance, &offset, FALSE, 0};
    IDWriteGlyphRunAnalysis *analysis = win_analyze(f, &run, shift, 0);
    if (!analysis) return false;
    RECT b;
    bool ok = true;
    if (win_bounds(analysis, &b)) {
        const LONG w = b.right - b.left, h = b.bottom - b.top;
        const size_t bytes = (size_t)w * (size_t)h;
        ok = w <= 2 * VV_GLYPH_SIDE && h <= 2 * VV_GLYPH_SIDE &&
            vv_reserve((void **)&f->pixels, &f->pixel_capacity, bytes, 1, UINT32_MAX / 2) &&
            SUCCEEDED(IDWriteGlyphRunAnalysis_CreateAlphaTexture(analysis, DWRITE_TEXTURE_ALIASED_1x1, &b,
            f->pixels, (UINT32)bytes));
        if (ok) *out = (VvBitmap){(int)b.left, (int)b.top, (int)w, (int)h, false, f->pixels};
    }
    IDWriteGlyphRunAnalysis_Release(analysis);
    return ok;
}
#else
typedef int vivid_raster_win_unused;
#endif
