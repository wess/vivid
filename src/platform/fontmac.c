#if defined(__APPLE__)
#include "../internal.h"

#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>

struct VvFont {
    CGColorSpaceRef gray;
    CTFontRef sizes[2][VV_GLYPH_SIDE / 2 + 1];
};

VvFont *vv_font_create(void) {
    VvFont *font = calloc(1, sizeof(*font));
    if (font && !(font->gray = CGColorSpaceCreateDeviceGray())) {
        free(font);
        return NULL;
    }
    return font;
}

void vv_font_destroy(VvFont *font) {
    if (!font) return;
    for (unsigned b = 0; b < 2; ++b)
        for (unsigned i = 0; i <= VV_GLYPH_SIDE / 2; ++i)
            if (font->sizes[b][i]) CFRelease(font->sizes[b][i]);
    CGColorSpaceRelease(font->gray);
    free(font);
}

static CTFontRef face(VvFont *font, unsigned pixels, bool bold) {
    CTFontRef *entry = &font->sizes[bold][pixels];
    if (!*entry) *entry = CTFontCreateUIFontForLanguage(
        bold ? kCTFontUIFontEmphasizedSystem : kCTFontUIFontSystem, pixels, NULL);
    return *entry;
}

float vv_font_baseline(VvFont *font, unsigned pixels, bool bold) {
    CTFontRef f = face(font, pixels, bold);
    return f ? (float)CTFontGetAscent(f) : (float)pixels;
}

bool vv_font_glyph(VvFont *font, uint32_t codepoint, unsigned pixels, bool bold,
                   VvGlyphMetrics *metrics, uint8_t *mask) {
    CTFontRef f = face(font, pixels, bold), fallback = NULL;
    if (!f) return false;
    UniChar chars[2] = {(UniChar)codepoint, 0};
    CFIndex count = 1;
    if (codepoint > 0xffff) {
        codepoint -= 0x10000;
        chars[0] = (UniChar)(0xd800 | (codepoint >> 10));
        chars[1] = (UniChar)(0xdc00 | (codepoint & 1023));
        count = 2;
    }
    CGGlyph glyphs[2] = {0};
    CTFontGetGlyphsForCharacters(f, chars, glyphs, count);
    if (!glyphs[0]) {
        CFStringRef str = CFStringCreateWithCharacters(NULL, chars, count);
        if (!str) return false;
        fallback = CTFontCreateForString(f, str, CFRangeMake(0, count));
        CFRelease(str);
        if (!fallback) return false;
        f = fallback;
        CTFontGetGlyphsForCharacters(f, chars, glyphs, count);
    }
    bool result = glyphs[0] != 0;
    if (result) {
        CGSize advance;
        CTFontGetAdvancesForGlyphs(f, kCTFontOrientationHorizontal, glyphs, &advance, 1);
        *metrics = (VvGlyphMetrics){.advance = (float)advance.width};
        CGRect bounds = CTFontGetBoundingRectsForGlyphs(f, kCTFontOrientationHorizontal, glyphs, NULL, 1);
        if (!CGRectIsEmpty(bounds)) {
            const int left = (int)floor(CGRectGetMinX(bounds)) - 1;
            const int bottom = (int)floor(CGRectGetMinY(bounds)) - 1;
            const int right = (int)ceil(CGRectGetMaxX(bounds)) + 1;
            const int top = (int)ceil(CGRectGetMaxY(bounds)) + 1;
            const int w = right - left, h = top - bottom;
            if (w > 0 && h > 0 && w <= VV_GLYPH_SIDE && h <= VV_GLYPH_SIDE) {
                memset(mask, 0, (size_t)w * (size_t)h);
                CGContextRef ctx = CGBitmapContextCreate(mask, (size_t)w, (size_t)h, 8,
                                                         (size_t)w, font->gray, kCGImageAlphaNone);
                if (ctx) {
                    CGContextSetGrayFillColor(ctx, 1, 1);
                    CGContextSetShouldSmoothFonts(ctx, false);
                    CGPoint position = CGPointMake(-left, -bottom);
                    CTFontDrawGlyphs(f, glyphs, &position, 1, ctx);
                    CGContextRelease(ctx);
                    *metrics = (VvGlyphMetrics){left, -top, w, h, (float)advance.width};
                }
            }
        }
    }
    if (fallback) CFRelease(fallback);
    return result;
}
#else
typedef int vivid_fontmac_unused;
#endif
