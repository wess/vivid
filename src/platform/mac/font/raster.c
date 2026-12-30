#if defined(__APPLE__)
#include "font.h"

static bool raster(VvFonts *f, unsigned id, uint32_t glyph, unsigned quarter, VvBitmap *out) {
    if (id >= f->count) return false;
    const Face *face = &f->faces[id];
    const CGGlyph g = (CGGlyph)glyph;
    const CGRect bounds = CTFontGetBoundingRectsForGlyphs(face->font,
        kCTFontOrientationHorizontal, &g, NULL, 1);
    *out = (VvBitmap){.color = face->color};
    if (CGRectIsEmpty(bounds)) return true;
    const double shift = quarter / 4.0;
    const int left = (int)floor(CGRectGetMinX(bounds) + shift) - 1,
        bottom = (int)floor(CGRectGetMinY(bounds)) - 1;
    const int right = (int)ceil(CGRectGetMaxX(bounds) + shift) + 1,
        top = (int)ceil(CGRectGetMaxY(bounds)) + 1;
    const int w = right - left, h = top - bottom;
    if (w <= 0 || h <= 0 || w > 2 * VV_GLYPH_SIDE || h > 2 * VV_GLYPH_SIDE) return false;
    const size_t channels = face->color ? 4 : 1, bytes = (size_t)w * (size_t)h * channels;
    if (bytes > f->pixel_capacity) {
        uint8_t *pixels = realloc(f->pixels, bytes);
        if (!pixels) return false;
        f->pixels = pixels;
        f->pixel_capacity = bytes;
    }
    memset(f->pixels, 0, bytes);
    CGContextRef ctx = CGBitmapContextCreate(f->pixels, (size_t)w, (size_t)h, 8, (size_t)w * channels,
        face->color ? f->rgb : f->gray, face->color ? kCGImageAlphaPremultipliedLast |
        kCGBitmapByteOrder32Big : (uint32_t)kCGImageAlphaNone);
    if (!ctx) return false;
    CGContextSetGrayFillColor(ctx, 1, 1);
    CGContextSetShouldSmoothFonts(ctx, false);
    CGContextSetAllowsFontSubpixelPositioning(ctx, true);
    CGContextSetShouldSubpixelPositionFonts(ctx, true);
    CGContextSetAllowsFontSubpixelQuantization(ctx, false);
    CGContextSetShouldSubpixelQuantizeFonts(ctx, false);
    const CGPoint at = CGPointMake(shift - left, -bottom);
    CTFontDrawGlyphs(face->font, &g, &at, 1, ctx);
    CGContextRelease(ctx);
    *out = (VvBitmap){left, -top, w, h, face->color, f->pixels};
    return true;
}

bool vv_font_raster(VvFonts *f, unsigned id, uint32_t glyph, unsigned quarter, VvBitmap *out) {
    void *drain = vv_drain_open();
    const bool ok = raster(f, id, glyph, quarter, out);
    vv_drain_close(drain);
    return ok;
}

static void element(void *context, const CGPathElement *e) {
    VividPath *path = context;
    const CGPoint *p = e->points;
#define AT(i) (float)p[i].x, (float)-p[i].y
    switch (e->type) {
        case kCGPathElementMoveToPoint: vivid_path_move(path, AT(0)); break;
        case kCGPathElementAddLineToPoint: vivid_path_line(path, AT(0)); break;
        case kCGPathElementAddQuadCurveToPoint: vivid_path_quad(path, AT(0), AT(1)); break;
        case kCGPathElementAddCurveToPoint: vivid_path_cubic(path, AT(0), AT(1), AT(2)); break;
        case kCGPathElementCloseSubpath: vivid_path_close(path); break;
    }
#undef AT
}

bool vv_font_outline(VvFonts *f, unsigned id, uint32_t glyph, VividPath *path) {
    if (id >= f->count || f->faces[id].color) return false;
    CGPathRef shape = CTFontCreatePathForGlyph(f->faces[id].font, (CGGlyph)glyph, NULL);
    if (shape) CGPathApply(shape, path, element);
    CGPathRelease(shape);
    return true;
}

#else
typedef int vivid_raster_mac_unused;
#endif
