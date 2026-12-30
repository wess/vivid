#ifndef VIVID_WIN_FONT_H
#define VIVID_WIN_FONT_H

#include "base.h"

#include <initguid.h>
#include <dwrite_3.h>

typedef struct {
    uint64_t key;
    IDWriteFontFace *face;
    IDWriteFontFace4 *images;
    IDWriteTextFormat *format;
    IDWriteTypography *features;
    IDWriteFontCollection *collection;
    WCHAR *family;
    unsigned weight;
    bool italic, color, loose;
    float pixels;
} WinFace;

typedef struct { const IDWriteFontFace *face; float pixels; unsigned id; } WinSeen;

struct VvFonts {
    IDWriteFactory5 *factory;
    IDWriteFontCollection *system, *added;
    IDWriteInMemoryFontFileLoader *loader;
    IDWriteFontFile **files;
    unsigned file_count, file_capacity;
    WinFace *faces;
    unsigned count, capacity;
    unsigned *slots, slot_capacity;
    WinSeen seen[64];
    WCHAR locale[LOCALE_NAME_MAX_LENGTH];
    WCHAR *units;
    uint32_t *map;
    unsigned unit_capacity, map_capacity;
    uint8_t *pixels, *layer;
    unsigned pixel_capacity, layer_capacity;
};

bool win_face_of(VvFonts *fonts, IDWriteFontFace *face, float pixels, unsigned *id);

bool win_emoji(VvFonts *fonts, const WinFace *face, uint32_t glyph, float shift, VvBitmap *out);
bool win_colored(VvFonts *fonts, const WinFace *face, uint32_t glyph);

bool win_choose(const VvFonts *fonts, const VvWish *wish, WinFace *face);

IDWriteGlyphRunAnalysis *win_analyze(VvFonts *fonts, const DWRITE_GLYPH_RUN *run, float x, float y);
bool win_bounds(IDWriteGlyphRunAnalysis *analysis, RECT *bounds);

#endif
