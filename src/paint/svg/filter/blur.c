#include "filter.h"

enum { SHIFT = 8, LANES = 64, MOST_RADIUS = 16000 };
typedef struct { unsigned r; float whole, edge; } Box;

static Box plan(float deviation) {
    const float v = deviation * deviation / 3;
    const float r = floorf(vv_min((sqrtf(12 * v + 1) - 1) / 2, MOST_RADIUS));
    const float part = vv_clamp((2 * r + 1) * (r * (r + 1) - 3 * v) / (6 * (v - (r + 1) * (r + 1))), 0, 1);
    const float all = 2 * r + 1 + 2 * part;
    return (Box){(unsigned)r, 1 / all, part / all};
}

static inline void pass(Box b, const uint32_t *restrict from, uint32_t *restrict to, unsigned n,
                        const unsigned lanes) {
    uint32_t sum[LANES] = {0};
    const size_t before = lanes, after = (size_t)(b.r * 2 + 1) * lanes;
    for (unsigned k = 0; k < b.r && k < n; ++k)
        for (unsigned i = 0; i < lanes; ++i) sum[i] += from[(size_t)(b.r + 1 + k) * lanes + i];
    for (unsigned k = 0; k < n; ++k, from += lanes, to += lanes)
        for (unsigned i = 0; i < lanes; ++i) {
            const uint32_t enter = from[after + i], leave = from[i];
            sum[i] += enter;
            to[i] = (uint32_t)((float)(int32_t)sum[i] * b.whole +
                (float)(int32_t)(leave + from[after + lanes + i]) * b.edge + 0.5f);
            sum[i] -= from[before + i];
        }
}

static uint32_t *room(VvFilter *f, unsigned n, unsigned pad, unsigned lanes, size_t *bytes) {
    *bytes = ((size_t)n + 2 * (size_t)pad) * lanes * 2 * sizeof(uint32_t);
    if (*bytes > *f->c->doc->memory || !vv_spend(f->c->doc, (int64_t)(*bytes / 16))) return NULL;
    uint32_t *out = calloc(1, *bytes);
    if (out) *f->c->doc->memory -= *bytes;
    return out;
}

static inline void thrice(Box b, uint32_t *a, uint32_t *z, unsigned n, const unsigned lanes) {
    const size_t pad = (size_t)(b.r + 1) * lanes;
    pass(b, a, z + pad, n, lanes);
    pass(b, z, a + pad, n, lanes);
    pass(b, a, z + pad, n, lanes);
}

static uint32_t narrow(const uint32_t c[4]) {
    const uint32_t half = 1u << (SHIFT - 1);
    return (c[0] + half) >> SHIFT | (c[1] + half) >> SHIFT << 8 | (c[2] + half) >> SHIFT << 16 |
        (c[3] + half) >> SHIFT << 24;
}

static bool across(VvFilter *f, VvLayer *l, float deviation) {
    const Box b = plan(deviation);
    const unsigned pad = b.r + 1;
    const VvBounds t = l->touched, w = vv_bounds_overlap(vv_bounds_grow(t, (float)pad * 3, 0), l->box);
    const unsigned n = (unsigned)vv_wide(w), at = (unsigned)(t.left - w.left), count = (unsigned)vv_wide(t);
    size_t bytes;
    uint32_t *a = vv_stage_spend(f, w, 6) ? room(f, n, pad, 4, &bytes) : NULL;
    if (!a) return false;
    uint32_t *const z = a + ((size_t)n + 2 * pad) * 4;
    for (int y = t.top; y < t.bottom; ++y) {
        uint32_t *row = vv_layer_at(l, w.left, y), *in = a + pad * 4;
        memset(in, 0, (size_t)n * 16);
        in += at * 4;
        for (unsigned i = 0; i < count; ++i)
            for (unsigned k = 0; k < 4; ++k) in[i * 4 + k] = (row[at + i] >> k * 8 & 255) << SHIFT;
        thrice(b, a, z, n, 4);
        for (unsigned i = 0; i < n; ++i) row[i] = narrow(z + (pad + i) * 4);
    }
    *f->c->doc->memory += bytes;
    free(a);
    l->touched = w;
    return true;
}

/* Several columns at once, because that reads memory in order. */
static bool down(VvFilter *f, VvLayer *l, float deviation) {
    enum { SIDE = LANES / 4 };
    const Box b = plan(deviation);
    const unsigned pad = b.r + 1;
    const VvBounds t = l->touched, w = vv_bounds_overlap(vv_bounds_grow(t, 0, (float)pad * 3), l->box);
    const unsigned n = (unsigned)vv_high(w), at = (unsigned)(t.top - w.top), count = (unsigned)vv_high(t);
    size_t bytes;
    uint32_t *a = vv_stage_spend(f, w, 9) ? room(f, n, pad, LANES, &bytes) : NULL;
    if (!a) return false;
    uint32_t *const z = a + ((size_t)n + 2 * pad) * LANES;
    for (int x = t.left; x < t.right; x += SIDE) {
        const unsigned wide = t.right - x < SIDE ? (unsigned)(t.right - x) : SIDE;
        uint32_t *in = a + (size_t)pad * LANES;
        memset(in, 0, (size_t)n * LANES * 4);
        in += (size_t)at * LANES;
        for (unsigned y = 0; y < count; ++y, in += LANES) {
            const uint32_t *row = vv_layer_at(l, x, t.top + (int)y);
            for (unsigned i = 0; i < wide * 4; ++i) in[i] = (row[i / 4] >> i % 4 * 8 & 255) << SHIFT;
        }
        thrice(b, a, z, n, LANES);
        for (unsigned y = 0; y < n; ++y) {
            uint32_t *row = vv_layer_at(l, x, w.top + (int)y);
            for (unsigned i = 0; i < wide; ++i) row[i] = narrow(z + ((size_t)(pad + y) * SIDE + i) * 4);
        }
    }
    *f->c->doc->memory += bytes;
    free(a);
    l->touched = w;
    return true;
}

bool vv_fe_blur(VvFilter *f, VvStage *s, float x, float y) {
    const float least = 0.05f;
    if (vv_wide(s->layer.touched) <= 0) return true;
    if (x >= least && !across(f, &s->layer, vv_min(x, MOST_RADIUS))) return false;
    return !(y >= least) || down(f, &s->layer, vv_min(y, MOST_RADIUS));
}
