#include "filter.h"

enum { KERNEL = 1024 };
typedef struct {
    const VvLayer *from;
    VvBounds whole;
    float kernel[KERNEL];
    int across, down, left, up;
    enum { DUPLICATE, WRAP, NOTHING } edge;
    bool keep;
} Convolve;

static bool read(const VvFilter *f, unsigned node, Convolve *k, float *bias) {
    unsigned across;
    const unsigned down = vv_fe_order(f, node, &across);
    float v[KERNEL], sum = 0;
    if (across > KERNEL || down > KERNEL || across * down > KERNEL) return false;
    const unsigned n = across * down;
    if (vv_fe_numbers(f, node, VV_AT_KERNEL, v, n) != n) return false;
    for (unsigned i = 0; i < n; ++i) sum += v[i];
    if (fabsf(sum) < 1e-6f) sum = 1;
    const float by = vv_fe_number(f, node, VV_AT_DIVISOR, sum);
    const float x = truncf(vv_fe_number(f, node, VV_AT_TARGET_X, floorf((float)across / 2)));
    const float y = truncf(vv_fe_number(f, node, VV_AT_TARGET_Y, floorf((float)down / 2)));
    if (by == 0 || !(x >= 0) || !(x < (float)across) || !(y >= 0) || !(y < (float)down)) return false;
    for (unsigned i = 0; i < n; ++i) k->kernel[n - 1 - i] = v[i] / by;
    const VvSlice edge = vv_svg_get(f->c->doc, node, VV_AT_EDGE_MODE);
    k->edge = vv_is(edge, "none") ? NOTHING : vv_is(edge, "wrap") ? WRAP : DUPLICATE;
    k->keep = vv_is(vv_svg_get(f->c->doc, node, VV_AT_PRESERVE_ALPHA), "true");
    k->across = (int)across;
    k->down = (int)down;
    k->left = (int)x;
    k->up = (int)y;
    *bias = vv_fe_number(f, node, VV_AT_BIAS, 0);
    return true;
}

static inline int inside(int at, int from, int to, int edge) {
    if (at >= from && at < to) return at;
    if (edge == NOTHING) return INT32_MIN;
    if (edge == DUPLICATE) return at < from ? from : to - 1;
    const int v = (at - from) % (to - from);
    return from + (v < 0 ? v + to - from : v);
}

static inline uint32_t get(const Convolve *k, int x, int y) {
    const VvBounds b = k->from->touched;
    return x >= b.left && x < b.right && y >= b.top && y < b.bottom ? *vv_layer_at(k->from, x, y) : 0;
}

static inline void add(float v[4], uint32_t p, float by) {
    uint8_t c[4];
    memcpy(c, &p, 4);
    for (unsigned i = 0; i < 4; ++i) v[i] += (float)c[i] * by;
}

static void sum(const Convolve *k, int x, int y, float v[4]) {
    const float *m = k->kernel;
    const VvBounds b = k->from->touched;
    const int left = x - k->left, top = y - k->up;
    if (left >= b.left && left + k->across <= b.right && top >= b.top &&
            top + k->down <= b.bottom && !k->keep) {
        for (int row = 0; row < k->down; ++row) {
            const uint32_t *p = vv_layer_at(k->from, left, top + row);
            for (int i = 0; i < k->across; ++i) add(v, p[i], *m++);
        }
        for (unsigned i = 0; i < 4; ++i) v[i] /= 255;
        return;
    }
    for (int row = 0; row < k->down; ++row) {
        const int sy = inside(top + row, k->whole.top, k->whole.bottom, k->edge);
        for (int i = 0; i < k->across; ++i, ++m) {
            const uint32_t p = get(k, inside(left + i, k->whole.left, k->whole.right, k->edge), sy);
            if (p) add(v, p, k->keep ? *m / (float)(p >> 24) : *m / 255);
        }
    }
}

static uint32_t at(const Convolve *k, int x, int y, float bias) {
    float v[4] = {0};
    sum(k, x, y, v);
    const float a = k->keep ? (float)(get(k, x, y) >> 24) / 255 : v[3] + bias;
    const float alpha = vv_clamp(a, 0, 1);
    uint8_t out[4] = {0, 0, 0, (uint8_t)(alpha * 255 + 0.5f)};
    for (unsigned c = 0; c < 3; ++c) {
        const float one = v[c] + bias * a;
        out[c] = (uint8_t)((k->keep ? vv_clamp(one, 0, 1) * alpha : vv_clamp(one, 0, alpha)) * 255 + 0.5f);
    }
    return vv_pack_pixel(out);
}

bool vv_fe_convolve(VvFilter *f, const VvStep *step, const VvStage *from, VvStage *out) {
    Convolve k = {.from = &from->layer, .whole = f->whole};
    float bias;
    if (!vv_spend(f->c->doc, 5000) || !vv_stage_open(f, out)) return false;
    out->linear = from->linear;
    if (!read(f, step->node, &k, &bias)) return true;
    vv_tinge(f, bias > 0);
    const VvBounds r = from->layer.touched, w = f->whole;
    const bool edge = r.left <= w.left || r.top <= w.top || r.right >= w.right || r.bottom >= w.bottom;
    const bool everywhere = bias > 0 || (k.edge != NOTHING && edge && vv_wide(r) > 0);
    const VvBounds t = everywhere ? f->reach :
        vv_bounds_overlap(vv_bounds_grow(r, (float)k.across, (float)k.down), f->reach);
    const int64_t taps = (int64_t)k.across * k.down, wide = vv_wide(r) - k.across, high = vv_high(r) - k.down;
    const int64_t near = (int64_t)vv_wide(t) * vv_high(t) - (wide > 0 && high > 0 ? wide * high : 0);
    if (!vv_stage_spend(f, t, 5 + taps * (k.keep ? 2 : 1)) || !vv_spend(f->c->doc, near * taps * 3))
        return false;
    for (int y = t.top; y < t.bottom; ++y) {
        uint32_t *to = vv_layer_at(&out->layer, t.left, y);
        for (int x = t.left; x < t.right; ++x) *to++ = at(&k, x, y, bias);
    }
    out->layer.touched = t;
    return true;
}
