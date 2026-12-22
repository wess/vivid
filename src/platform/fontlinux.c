#if defined(__linux__)
#include "../internal.h"

#include <fontconfig/fontconfig.h>
#include <ft2build.h>
#include FT_FREETYPE_H

struct VvFont {
    FT_Library library;
    FcConfig *config;
    FT_Face faces[2];
    unsigned size[2];
};

static FT_Face load(VvFont *font, bool bold) {
    FcPattern *query = FcPatternCreate();
    if (!query) return NULL;
    FcPatternAddString(query, FC_FAMILY, (const FcChar8 *)"sans-serif");
    FcPatternAddInteger(query, FC_WEIGHT, bold ? FC_WEIGHT_BOLD : FC_WEIGHT_REGULAR);
    FcConfigSubstitute(font->config, query, FcMatchPattern);
    FcDefaultSubstitute(query);
    FcResult result;
    FcPattern *match = FcFontMatch(font->config, query, &result);
    FcPatternDestroy(query);
    if (!match) return NULL;
    FcChar8 *file;
    int index = 0;
    FT_Face f = NULL;
    FcPatternGetInteger(match, FC_INDEX, 0, &index);
    if (FcPatternGetString(match, FC_FILE, 0, &file) == FcResultMatch)
        FT_New_Face(font->library, (const char *)file, index, &f);
    FcPatternDestroy(match);
    return f;
}

VvFont *vv_font_create(void) {
    VvFont *font = calloc(1, sizeof(*font));
    if (!font) return NULL;
    if (!FT_Init_FreeType(&font->library)) font->config = FcInitLoadConfigAndFonts();
    if (font->config) {
        font->faces[0] = load(font, false);
        font->faces[1] = load(font, true);
    }
    if (!font->faces[0] || !font->faces[1]) { vv_font_destroy(font); return NULL; }
    return font;
}

void vv_font_destroy(VvFont *font) {
    if (!font) return;
    for (unsigned i = 0; i < 2; ++i)
        if (font->faces[i]) FT_Done_Face(font->faces[i]);
    if (font->library) FT_Done_FreeType(font->library);
    if (font->config) FcConfigDestroy(font->config);
    free(font);
}

static FT_Face face(VvFont *font, unsigned pixels, bool bold) {
    FT_Face f = font->faces[bold];
    if (font->size[bold] != pixels) {
        if (FT_Set_Pixel_Sizes(f, 0, pixels)) return NULL;
        font->size[bold] = pixels;
    }
    return f;
}

float vv_font_baseline(VvFont *font, unsigned pixels, bool bold) {
    FT_Face f = face(font, pixels, bold);
    return f ? (float)f->size->metrics.ascender / 64 : (float)pixels;
}

bool vv_font_glyph(VvFont *font, uint32_t cp, unsigned pixels, bool bold,
                   VvGlyphMetrics *metrics, uint8_t *mask) {
    FT_Face f = face(font, pixels, bold);
    if (!f) return false;
    FT_UInt index = FT_Get_Char_Index(f, cp);
    if (!index && cp != 0xfffd) return false;
    if (FT_Load_Glyph(f, index, FT_LOAD_RENDER | FT_LOAD_TARGET_NORMAL)) return false;
    const FT_GlyphSlot g = f->glyph;
    const FT_Bitmap *bmp = &g->bitmap;
    *metrics = (VvGlyphMetrics){.advance = (float)g->advance.x / 64};
    if (bmp->width > VV_GLYPH_SIDE || bmp->rows > VV_GLYPH_SIDE ||
        bmp->pixel_mode != FT_PIXEL_MODE_GRAY || bmp->pitch < 0) return true;
    metrics->x = g->bitmap_left;
    metrics->y = -g->bitmap_top;
    metrics->width = (int)bmp->width;
    metrics->height = (int)bmp->rows;
    for (unsigned row = 0; row < bmp->rows; ++row)
        memcpy(mask + (size_t)row * bmp->width, bmp->buffer + (size_t)row * (size_t)bmp->pitch,
               bmp->width);
    return true;
}
#else
typedef int vivid_fontlinux_unused;
#endif
