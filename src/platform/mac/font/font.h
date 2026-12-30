#ifndef VIVID_MAC_FONT_H
#define VIVID_MAC_FONT_H

#include "../../../internal.h"
#include "../../../task/drain.h"

#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>

typedef struct { uint64_t key; CTFontRef font; bool color; } Face;

struct VvFonts {
    CGColorSpaceRef gray, rgb;
    Face *faces;
    unsigned count, capacity;
    unsigned *slots, slot_capacity;
    CFMutableArrayRef added;
    uint8_t *pixels;
    size_t pixel_capacity;
    UniChar *units;
    uint32_t *map;
    unsigned unit_capacity, map_capacity;
};

bool font_find(const VvFonts *f, uint64_t key, unsigned *id);
unsigned font_keep(VvFonts *f, uint64_t key, CTFontRef font);

CTFontRef font_choose(const VvFonts *f, const VvWish *wish);

#endif
