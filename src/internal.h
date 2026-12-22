#ifndef VIVID_INTERNAL_H
#define VIVID_INTERNAL_H

#include "vivid.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum {
    VV_ATLAS = 1024, VV_ATLAS_BYTES = VV_ATLAS * VV_ATLAS * 4,
    VV_GLYPHS = 4096, VV_IMAGES = 128, VV_SPRINGS = 128,
    VV_STRINGS = 65536, VV_DEPTH = 64, VV_GLYPH_SIDE = 192
};

typedef struct {
    VividRect rect, clip;
    VividColor top, bottom, stroke;
    float shape[4]; /* Radius, border, blur, texture flag. */
    VividRect uv;
} VvInstance;

#define VV_ATTRIBUTES(X) \
    X(0, rect) X(1, clip) X(2, top) X(3, bottom) X(4, stroke) X(5, shape) X(6, uv)

_Static_assert(sizeof(VvInstance) == 7 * 16, "instance ABI");

typedef struct {
    VividNode desc;
    VividRect rect, clip;
    float measured_w, measured_h, scroll_limit;
    VividKey key;
    VividId parent, first, last, next;
    unsigned depth;
} VvNode;

typedef struct {
    int x, y, width, height;
    float advance;
} VvGlyphMetrics;
typedef struct {
    uint64_t key;
    VvGlyphMetrics metrics;
    VividRect uv;
} VvGlyph;
typedef struct { VividKey key; VividRect uv; } VvImage;
typedef struct {
    VividKey key;
    float value, velocity, target, response;
    double time;
    uint64_t seen;
} VvSpring;

typedef struct VvFont VvFont;
struct Vivid {
    VividApp app;
    void *state;
    VvNode *nodes;
    VvInstance *instances;
    unsigned count, instance_count;
    unsigned atlas_x, atlas_y, atlas_row, glyph_count, image_count;
    uint64_t atlas_revision, atlas_generation, frame;
    uint64_t atlas_rows[VV_ATLAS];
    VvGlyph glyphs[VV_GLYPHS];
    VvImage images[VV_IMAGES];
    VvSpring springs[VV_SPRINGS];
    char strings[VV_STRINGS];
    unsigned strings_used;
    uint8_t *atlas;
    VvFont *font;
    float width, height, scale;
    double time;
    VividKey hover, focus, capture;
    bool dirty, active, overflow, atlas_full, building;
};

static inline float vv_clamp(float x, float lo, float hi) {
    return fminf(fmaxf(x, lo), hi);
}
static inline bool vv_inside(VividRect r, float x, float y) {
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}
VividRect vv_intersect(VividRect a, VividRect b);
void vv_layout(Vivid *ui);
void vv_paint(Vivid *ui);
float vv_text_width(Vivid *ui, const char *text, float size, bool bold);
void vv_text_paint(Vivid *ui, const VvNode *node);
void vv_instance(Vivid *ui, VvInstance instance);
uint32_t vv_utf8(const char **text);
void vv_atlas_reset(Vivid *ui);
unsigned vv_atlas_rows(const Vivid *ui, uint64_t revision, unsigned *first);

VvFont *vv_font_create(void);
void vv_font_destroy(VvFont *font);
bool vv_font_glyph(VvFont *font, uint32_t codepoint, unsigned pixels, bool bold,
                   VvGlyphMetrics *metrics, uint8_t *mask);
float vv_font_baseline(VvFont *font, unsigned pixels, bool bold);

double vv_now(void);
int vv_native(Vivid *ui, unsigned frames);

#endif
