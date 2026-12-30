#include "filter.h"

typedef enum { OVER, IN, OUT, ATOP, XOR, SUM } Operator;

static inline uint32_t compose(Operator o, uint32_t top, uint32_t below) {
    const uint32_t a = top >> 24, b = below >> 24;
    const uint32_t x = o == IN || o == ATOP ? b : o == OUT || o == XOR ? 255 - b : 255;
    const uint32_t y = o == IN || o == OUT ? 0 : 255 - a;
    return (x == 255 ? top : vv_scale_pixel(top, x)) + vv_scale_pixel(below, y);
}

#define EACH(cost, out) \
    const VvBounds t = vv_bounds_join(top->layer.touched, s->layer.touched); \
    if (!vv_stage_spend(f, t, cost)) return false; \
    for (int y = t.top; y < t.bottom; ++y) { \
        uint32_t *restrict to = vv_layer_at(&s->layer, t.left, y); \
        const uint32_t *restrict from = vv_layer_at(&top->layer, t.left, y); \
        for (int i = 0; i < vv_wide(t); ++i) to[i] = out; \
    } \
    s->layer.touched = t; \
    return true

static bool over(VvFilter *f, const VvStage *top, VvStage *s) { EACH(1, compose(OVER, from[i], to[i])); }
static bool in(VvFilter *f, const VvStage *top, VvStage *s) { EACH(1, compose(IN, from[i], to[i])); }
static bool out_of(VvFilter *f, const VvStage *top, VvStage *s) { EACH(1, compose(OUT, from[i], to[i])); }
static bool atop(VvFilter *f, const VvStage *top, VvStage *s) { EACH(1, compose(ATOP, from[i], to[i])); }
static bool either(VvFilter *f, const VvStage *top, VvStage *s) { EACH(1, compose(XOR, from[i], to[i])); }
static bool modes(VvFilter *f, unsigned mode, const VvStage *top, VvStage *s) {
    EACH(vv_mode_cost(mode), vv_mode_pixel(mode, from[i], to[i]));
}

bool vv_fe_over(VvFilter *f, const VvStage *top, VvStage *s) { return over(f, top, s); }

bool vv_fe_blend(VvFilter *f, const VvStep *step, const VvStage *top, VvStage *s) {
    const unsigned mode = vv_svg_mode(vv_svg_get(f->c->doc, step->node, VV_AT_MODE));
    return mode ? modes(f, mode, top, s) : over(f, top, s);
}

static uint32_t sum(uint32_t p, uint32_t q, const float k[4]) {
    float v[4];
    uint8_t out[4];
    for (unsigned i = 0; i < 4; ++i) {
        const float a = (float)(p >> i * 8 & 255), b = (float)(q >> i * 8 & 255);
        v[i] = vv_clamp(k[0] * a * b / 255 + k[1] * a + k[2] * b + k[3] * 255, 0, 255);
    }
    for (unsigned i = 0; i < 4; ++i) out[i] = (uint8_t)(vv_min(v[i], v[3]) + 0.5f);
    return vv_pack_pixel(out);
}

static bool arithmetic(VvFilter *f, const float k[4], const VvStage *top, VvStage *s) {
    vv_tinge(f, k[3] > 0);
    if (k[3] > 0) s->layer.touched = s->layer.box;
    EACH(3, sum(from[i], to[i], k));
}

bool vv_fe_composite(VvFilter *f, const VvStep *step, const VvStage *top, VvStage *s) {
    const VvSlice t = vv_svg_get(f->c->doc, step->node, VV_AT_OPERATOR);
    if (vv_is(t, "in")) return in(f, top, s);
    if (vv_is(t, "out")) return out_of(f, top, s);
    if (vv_is(t, "atop")) return atop(f, top, s);
    if (vv_is(t, "xor")) return either(f, top, s);
    if (!vv_is(t, "arithmetic")) return over(f, top, s);
    float k[4];
    for (unsigned i = 0; i < 4; ++i) k[i] = vv_fe_number(f, step->node, (VvSvgName)(VV_AT_K1 + i), 0);
    return arithmetic(f, k, top, s);
}
