#ifndef VIVID_FILTER_H
#define VIVID_FILTER_H
#include "../svg.h"

enum {
    VV_FILTERS = 16,
    VV_FILTER_STEPS = 4096,
    VV_FILTER_AREA = 8 << 20,
    VV_FILTER_OCTAVES = 9
};

typedef struct {
    VvLayer layer;
    bool linear;
} VvStage;

typedef struct { VividColor color; float alpha; bool own; } VvGlow;

typedef enum {
    VV_NO_FUNCTION, VV_BRIGHTNESS, VV_CONTRAST, VV_GRAYSCALE, VV_HUE_ROTATE, VV_INVERT,
    VV_OPACITY, VV_SATURATE, VV_SEPIA
} VvFunction;

typedef struct {
    unsigned node;
    uint8_t tag, function;
    bool linear;
    bool alpha, below;
    bool named;
    unsigned from, on; /* Zero is the drawing itself. */
    unsigned uses;
    float v[4];
    VvGlow glow;
    VvSlice name;
    VividRect area;
    VvBounds part;
    VvBounds tile;
    VvBounds need;
    VvStage out;
} VvStep;

typedef struct {
    VvSvg *c;
    const VvStyle *s;
    VividRect area;
    VvBounds whole;
    VvBounds reach;
    float sx, sy;
    VvStep *steps;
    unsigned count, capacity;
} VvFilter;

bool vv_stage_open(VvFilter *f, VvStage *out);
void vv_stage_close(VvFilter *f, VvStage *s);
bool vv_stage_copy(VvFilter *f, const VvStage *from, VvStage *out);
void vv_stage_crop(VvFilter *f, VvLayer *l, VvBounds to);
bool vv_stage_space(VvFilter *f, VvStage *s, bool linear);

bool vv_stage_spend(VvFilter *f, VvBounds b, int64_t cost);
void vv_tinge(VvFilter *f, bool colored);
VvBounds vv_bounds_grow(VvBounds b, float x, float y);
VvBounds vv_bounds_shift(VvBounds b, int x, int y);
uint32_t vv_glow_pixel(VvFilter *f, const VvGlow *glow, bool linear);
static inline int vv_wide(VvBounds b) { return b.right - b.left; }
static inline int vv_high(VvBounds b) { return b.bottom - b.top; }

bool vv_fe_blur(VvFilter *f, VvStage *s, float x, float y);
bool vv_fe_morph(VvFilter *f, VvStage *s, float x, float y, bool grow);
bool vv_fe_matrix(VvFilter *f, const VvStep *step, VvStage *s);
bool vv_fe_transfer(VvFilter *f, const VvStep *step, VvStage *s);
bool vv_fe_flood(VvFilter *f, const VvGlow *glow, VvStage *s);
bool vv_fe_tint(VvFilter *f, const VvGlow *glow, VvStage *s);

bool vv_fe_over(VvFilter *f, const VvStage *top, VvStage *s);
bool vv_fe_blend(VvFilter *f, const VvStep *step, const VvStage *top, VvStage *s);
bool vv_fe_composite(VvFilter *f, const VvStep *step, const VvStage *top, VvStage *s);

bool vv_fe_shift(VvFilter *f, const VvStage *from, int x, int y, VvStage *out);
bool vv_fe_tile(VvFilter *f, const VvStage *from, VvBounds part, VvStage *out);
bool vv_fe_displace(VvFilter *f, const VvStep *step, const VvStage *from, const VvStage *map, VvStage *out);
bool vv_fe_convolve(VvFilter *f, const VvStep *step, const VvStage *from, VvStage *out);
bool vv_fe_noise(VvFilter *f, const VvStep *step, VvStage *out);
bool vv_fe_light(VvFilter *f, const VvStep *step, const VvStage *from, VvStage *out);
bool vv_fe_image(VvFilter *f, const VvStep *step, VvStage *out);

float vv_fe_number(const VvFilter *f, unsigned node, VvSvgName name, float otherwise);
unsigned vv_fe_numbers(const VvFilter *f, unsigned node, VvSvgName name, float *out, unsigned most);
unsigned vv_fe_order(const VvFilter *f, unsigned node, unsigned *across);
VvStep *vv_fe_add(VvFilter *f);
VvBounds vv_fe_pixels(VvMatrix m, VividRect area);
bool vv_fe_read(VvFilter *f, unsigned filter, const VividRect *box);
bool vv_fe_function(VvFilter *f, VvSlice name, VvSlice in, const VividRect *box, bool spreads);
VvBounds vv_fe_need(VvFilter *f, VvBounds shown);
bool vv_fe_run(VvFilter *f, VvStage *s);
#endif
