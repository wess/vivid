#ifndef VIVID_SVG_LETTER_H
#define VIVID_SVG_LETTER_H
#include "../svg.h"

enum { VV_LETTER_EM = 160 };

/* Documents from strangers can't fill the memory with fonts. */
enum { VV_DRAWN_RECENT = 256, VV_DRAWN_FACES = 1024 };
struct VvDrawnFonts {
    struct { uint64_t key; unsigned font; } recent[VV_DRAWN_RECENT];
    unsigned next, count;
    uint8_t faces[8192];
};

typedef struct {
    VvStyle style;
    unsigned font;
    float ascent, descent, xheight, underline, strike, thickness, below, above;
    float raise;
    int subs, supers;
    unsigned over, under, through;
    unsigned fitted;
    float length;
    bool squeeze;
} VvLook;

/* A position that isn't given is NaN. */
typedef struct { float x, y, dx, dy, turn; uint32_t at; unsigned look, route; bool fresh; } VvLetter;

typedef struct { uint32_t glyph; uint16_t font; unsigned look; VvMatrix m; } VvPlaced;
typedef struct { VvMatrix m; VividRect box; unsigned look; } VvBar;

typedef struct { unsigned look, glyphs, glyph_count, bars, below, bar_count; } VvStrip;

typedef struct {
    VvSvg *c;
    VvLook *looks;
    VvLetter *letters;
    char *text;
    VvPlaced *placed;
    VvBar *bars;
    VvStrip *strips;
    unsigned look_count, look_capacity, letter_count, letter_capacity, used, text_capacity;
    unsigned placed_count, placed_capacity, bar_count, bar_capacity, strip_count, strip_capacity;
    VividRect box;
    bool blank, down;
} VvWriting;

typedef struct { VvPoint *points; float *lengths; unsigned count, capacity; float all; } VvRoute;

enum { VV_BOOK_SLOTS = 4096, VV_BOOK_SHOTS = 16, VV_BOOK_LONE = 512 };
typedef struct { uint32_t glyph, verb, verbs, value; uint16_t font; bool known, picture; } VvKnown;
typedef struct { uint32_t glyph; uint16_t font; int x, y; unsigned width, height; uint32_t *pixels; } VvShot;
struct VvLetterBook {
    VvKnown slots[VV_BOOK_SLOTS];
    struct { uint32_t code; unsigned font; VvGlyph glyph; } lone[VV_BOOK_LONE];
    VvShot shots[VV_BOOK_SHOTS];
    unsigned used, next;
    VividPath *store;
};
struct VvLetterBook *vv_letter_book(VvSvg *c);

bool vv_letter_room(VvSvg *c, void **items, unsigned *capacity, size_t count, size_t size);
void vv_letter_free(VvSvg *c, void *items, unsigned capacity, size_t size);

void vv_letter_gather(VvWriting *w, unsigned node, const VvStyle *s);
void vv_letter_font(VvSvg *c, VvLook *look);
void vv_letter_faces(VvSvg *c, const VvGlyphs *glyphs);
bool vv_letter_shape(VvWriting *w, unsigned from, unsigned to, VvGlyphs *out, unsigned *mark);
void vv_letter_place(VvWriting *w);
bool vv_letter_route(VvWriting *w, unsigned node, const VvStyle *s, VvRoute *out, float *start);
bool vv_letter_along(const VvRoute *route, float at, VvMatrix *out);
void vv_letter_route_free(VvSvg *c, VvRoute *route);
#endif
