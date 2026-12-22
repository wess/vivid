#if defined(_WIN32)
#include "../internal.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

struct VvFont {
    HDC dc;
    HGDIOBJ original;
    HFONT sizes[2][VV_GLYPH_SIDE / 2 + 1];
};

VvFont *vv_font_create(void) {
    VvFont *font = calloc(1, sizeof(*font));
    if (!font) return NULL;
    font->dc = CreateCompatibleDC(NULL);
    if (!font->dc) { free(font); return NULL; }
    font->original = GetCurrentObject(font->dc, OBJ_FONT);
    return font;
}

void vv_font_destroy(VvFont *font) {
    if (!font) return;
    SelectObject(font->dc, font->original);
    for (unsigned b = 0; b < 2; ++b)
        for (unsigned i = 0; i <= VV_GLYPH_SIDE / 2; ++i)
            if (font->sizes[b][i]) DeleteObject(font->sizes[b][i]);
    DeleteDC(font->dc);
    free(font);
}

static bool select_face(VvFont *font, unsigned pixels, bool bold) {
    HFONT *entry = &font->sizes[bold][pixels];
    if (!*entry)
        *entry = CreateFontW(-(int)pixels, 0, 0, 0, bold ? FW_SEMIBOLD : FW_NORMAL,
                             FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
                             CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    return *entry && SelectObject(font->dc, *entry);
}

float vv_font_baseline(VvFont *font, unsigned pixels, bool bold) {
    TEXTMETRICW m;
    return select_face(font, pixels, bold) && GetTextMetricsW(font->dc, &m) ?
           (float)m.tmAscent : (float)pixels;
}

bool vv_font_glyph(VvFont *font, uint32_t cp, unsigned pixels, bool bold,
                   VvGlyphMetrics *metrics, uint8_t *mask) {
    if (cp > 0xffff || !select_face(font, pixels, bold)) return false;
    WCHAR code = (WCHAR)cp;
    if (cp == 0x20 || cp == 0xa0) {
        SIZE extent;
        if (!GetTextExtentPoint32W(font->dc, &code, 1, &extent)) return false;
        *metrics = (VvGlyphMetrics){.advance = (float)extent.cx};
        return true;
    }
    WORD glyph;
    if (GetGlyphIndicesW(font->dc, &code, 1, &glyph, GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR ||
        glyph == 0xffff) return false;
    MAT2 transform = {.eM11 = {0, 1}, .eM22 = {0, 1}};
    GLYPHMETRICS m;
    uint8_t buffer[VV_GLYPH_SIDE * VV_GLYPH_SIDE];
    DWORD size = GetGlyphOutlineW(font->dc, glyph, GGO_GRAY8_BITMAP | GGO_GLYPH_INDEX,
                                  &m, sizeof(buffer), buffer, &transform);
    if (size == GDI_ERROR) {
        if (GetGlyphOutlineW(font->dc, glyph, GGO_METRICS | GGO_GLYPH_INDEX, &m, 0, NULL, &transform) ==
            GDI_ERROR || (m.gmBlackBoxX && m.gmBlackBoxY)) return false;
        size = 0;
    }
    *metrics = (VvGlyphMetrics){.advance = (float)m.gmCellIncX};
    const DWORD stride = (m.gmBlackBoxX + 3) & ~(DWORD)3;
    if (!size || m.gmBlackBoxX > VV_GLYPH_SIDE || m.gmBlackBoxY > VV_GLYPH_SIDE ||
        size < stride * m.gmBlackBoxY) return true;
    metrics->x = m.gmptGlyphOrigin.x;
    metrics->y = -m.gmptGlyphOrigin.y;
    metrics->width = (int)m.gmBlackBoxX;
    metrics->height = (int)m.gmBlackBoxY;
    for (DWORD y = 0; y < m.gmBlackBoxY; ++y)
        for (DWORD x = 0; x < m.gmBlackBoxX; ++x)
            mask[y * m.gmBlackBoxX + x] = (uint8_t)(buffer[y * stride + x] * 255u / 64u);
    return true;
}
#else
typedef int vivid_fontwin_unused;
#endif
