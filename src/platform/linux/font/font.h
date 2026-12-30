#ifndef VIVID_LINUX_FONT_H
#define VIVID_LINUX_FONT_H

#include "../../../internal.h"

#include <fontconfig/fontconfig.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_SIZES_H
#include <hb.h>

typedef struct {
    uint64_t key;
    FT_Face face;
    hb_face_t *shaper;
    char *axes;
} Source;

typedef struct { FT_Matrix slant; bool bold, slanted, unhinted; } Synthetic;

typedef struct {
    uint64_t key;
    unsigned source, style;
    float px, ratio;
    FT_Size size;
    hb_font_t *font;
    Synthetic synthetic;
    hb_feature_t *features;
    unsigned feature_count;
} Face;

typedef struct {
    uint64_t key;
    FcPattern *query;
    FcFontSet *others;
    VvFamily *names;
    unsigned name_count, weight;
    bool italic;
} Style;

typedef struct { void *data; FcPattern *pattern; } Added; /* The first face of a file owns the data. */

typedef struct { uint32_t code, at; uint16_t font; int8_t level; hb_script_t script; } Letter;
typedef struct { unsigned start, end; } Span;

struct VvFonts {
    FcConfig *config;
    FT_Library library;
    Source *sources;
    Face *faces;
    Style *styles;
    Added *added;
    unsigned source_count, source_capacity, face_count, face_capacity;
    unsigned style_count, style_capacity, added_count, added_capacity;
    unsigned *slots, slot_capacity;
    FcPattern *emoji;
    bool emoji_known;
    hb_buffer_t *buffer;
    uint8_t *pixels;
    size_t pixel_capacity;
    Letter *letters;
    Span *spans;
    unsigned letter_capacity, span_capacity;
};

#define FONT_NONE UINT32_MAX

unsigned font_style(VvFonts *f, const VvWish *wish);
/* A registered one gets its axes, and otherwise the caller destroys it. */
FcPattern *font_match(VvFonts *f, unsigned style, char axes[32]);
unsigned font_cover(VvFonts *f, unsigned face, const uint32_t *codes, unsigned count);
void font_match_free(VvFonts *f);

unsigned font_face(VvFonts *f, uint64_t key, const FcPattern *pattern, const char *axes,
                   unsigned style, float px);
unsigned font_find(const VvFonts *f, uint64_t key);
bool font_has(const VvFonts *f, unsigned face, uint32_t code);
void font_faces_free(VvFonts *f);

bool font_emoji(uint32_t code);
bool font_ignored(uint32_t code);

#endif
