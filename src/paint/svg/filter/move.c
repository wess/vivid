#include "filter.h"

bool vv_fe_shift(VvFilter *f, const VvStage *from, int x, int y, VvStage *out) {
    if (!vv_stage_open(f, out)) return false;
    const VvBounds t = vv_bounds_overlap(vv_bounds_shift(from->layer.touched, x, y), f->reach);
    if (!vv_stage_spend(f, t, 1)) return false;
    out->linear = from->linear;
    for (int row = t.top; row < t.bottom; ++row)
        memcpy(vv_layer_at(&out->layer, t.left, row), vv_layer_at(&from->layer, t.left - x, row - y),
            (size_t)vv_wide(t) * 4);
    out->layer.touched = t;
    return true;
}

static int inside(int at, int start, int size) {
    const int v = (at - start) % size;
    return v < 0 ? v + size : v;
}

bool vv_fe_tile(VvFilter *f, const VvStage *from, VvBounds part, VvStage *out) {
    if (!vv_stage_open(f, out)) return false;
    out->linear = from->linear;
    const VvBounds t = f->reach, r = from->layer.box;
    const int w = vv_wide(part), h = vv_high(part);
    if (w <= 0 || h <= 0 || vv_wide(from->layer.touched) <= 0) return true;
    if (!vv_stage_spend(f, t, 1) || !vv_spend(f->c->doc, (int64_t)vv_high(t) * (vv_wide(t) / w + 1) * 5))
        return false;
    for (int y = t.top; y < t.bottom; ++y) {
        const int sy = part.top + inside(y, part.top, h);
        uint32_t *to = vv_layer_at(&out->layer, t.left, y);
        if (sy < r.top || sy >= r.bottom) continue;
        for (int x = t.left; x < t.right;) {
            const int sx = part.left + inside(x, part.left, w);
            const int most = part.right - sx < t.right - x ? part.right - sx : t.right - x;
            const int a = sx > r.left ? sx : r.left, b = sx + most < r.right ? sx + most : r.right;
            if (b > a)
                memcpy(to + (x - t.left) + (a - sx), vv_layer_at(&from->layer, a, sy), (size_t)(b - a) * 4);
            x += most;
        }
    }
    out->layer.touched = t;
    return true;
}

static inline float amount(uint32_t p, unsigned channel) {
    const uint32_t a = p >> 24, v = p >> channel * 8 & 255;
    return (channel == 3 || a == 255 ? (float)v / 255 : a ? (float)v / (float)a : 0) - 0.5f;
}

static unsigned channel(const VvFilter *f, unsigned node, VvSvgName name) {
    const VvSlice t = vv_svg_get(f->c->doc, node, name);
    return vv_is(t, "R") ? 0 : vv_is(t, "G") ? 1 : vv_is(t, "B") ? 2 : 3;
}

bool vv_fe_displace(VvFilter *f, const VvStep *step, const VvStage *from, const VvStage *map, VvStage *out) {
    if (!vv_stage_open(f, out)) return false;
    const unsigned cx = channel(f, step->node, VV_AT_X_CHANNEL), cy = channel(f, step->node, VV_AT_Y_CHANNEL);
    const VvBounds r = from->layer.touched, w = f->whole;
    const VvBounds t = vv_bounds_overlap(vv_bounds_grow(r, fabsf(step->v[0]) / 2 + 1,
        fabsf(step->v[1]) / 2 + 1), f->reach);
    out->linear = from->linear;
    if (vv_wide(r) <= 0) return true;
    if (!vv_stage_spend(f, t, 5)) return false;
    for (int y = t.top; y < t.bottom; ++y) {
        uint32_t *to = vv_layer_at(&out->layer, t.left, y);
        const uint32_t *by = vv_layer_at(&map->layer, t.left, y);
        for (int x = t.left; x < t.right; ++x, ++to, ++by) {
            const float fx = (float)x + 0.5f + amount(*by, cx) * step->v[0],
                fy = (float)y + 0.5f + amount(*by, cy) * step->v[1];
            const int sx = (int)vv_floor(vv_clamp(fx, (float)w.left - 1, (float)w.right));
            const int sy = (int)vv_floor(vv_clamp(fy, (float)w.top - 1, (float)w.bottom));
            if (sx >= r.left && sx < r.right && sy >= r.top && sy < r.bottom)
                *to = *vv_layer_at(&from->layer, sx, sy);
        }
    }
    out->layer.touched = t;
    return true;
}
