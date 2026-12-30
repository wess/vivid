#include "svg.h"

static int64_t area(VvBounds b) { return (int64_t)(b.right - b.left) * (b.bottom - b.top); }

static uint32_t over(uint32_t v, uint32_t below) { return v + vv_scale_pixel(below, 255 - (v >> 24)); }

void vv_layer_multiply(VvSvg *c, VvLayer *l, const VvLayer *by, bool luminance) {
    const VvBounds t = l->touched, u = vv_bounds_overlap(t, by->touched);
    if (!vv_spend(c->doc, area(t))) return;
    for (int y = t.top; y < t.bottom; ++y) {
        uint32_t *restrict to = vv_layer_at(l, t.left, y);
        if (y < u.top || y >= u.bottom) { memset(to, 0, (size_t)(t.right - t.left) * 4); continue; }
        memset(to, 0, (size_t)(u.left - t.left) * 4);
        if (t.right > u.right) memset(to + (u.right - t.left), 0, (size_t)(t.right - u.right) * 4);
        to += u.left - t.left;
        const uint32_t *restrict from = vv_layer_at(by, u.left, y);
        const size_t n = (size_t)(u.right - u.left);
        if (!luminance) for (size_t i = 0; i < n; ++i) to[i] = vv_scale_pixel(to[i], from[i] >> 24);
        else for (size_t i = 0; i < n; ++i) {
            const uint32_t p = from[i], r = p & 255, g = p >> 8 & 255, b = p >> 16 & 255;
            to[i] = vv_scale_pixel(to[i], (r * 13933 + g * 46871 + b * 4732 + 32768) >> 16);
        }
    }
    l->touched = u;
}

void vv_layer_blend(VvSvg *c, const VvLayer *layer, float alpha) {
    const VvBounds t = vv_bounds_overlap(layer->touched, c->to->box);
    const uint32_t m = (uint32_t)(vv_clamp(alpha, 0, 1) * 255 + 0.5f);
    if (area(t) <= 0 || !m || !vv_spend(c->doc, area(t))) return;
    for (int y = t.top; y < t.bottom; ++y) {
        uint32_t *restrict to = vv_layer_at(c->to, t.left, y);
        const uint32_t *restrict from = vv_layer_at(layer, t.left, y);
        for (size_t i = 0; i < (size_t)(t.right - t.left); ++i)
            to[i] = over(vv_scale_pixel(from[i], m), to[i]);
    }
    c->to->touched = vv_bounds_join(c->to->touched, t);
}

static void fill(uint32_t *to, size_t n, uint32_t color) {
    if (color >> 24 == 255) for (size_t i = 0; i < n; ++i) to[i] = color;
    else for (size_t i = 0; i < n; ++i) to[i] = over(color, to[i]);
}

/* Eight pixels at a time, because the shape mostly covers all or none of them. */
static void solid(uint32_t *to, const uint8_t *mask, unsigned n, uint32_t color) {
    enum { RUN = 8 };
    for (unsigned i = 0; i < n;) {
        uint64_t all = 1;
        unsigned from = i;
        for (; n - i >= RUN; i += RUN) {
            memcpy(&all, mask + i, RUN);
            if (all != UINT64_MAX) break;
        }
        fill(to + from, i - from, color);
        const unsigned stop = n - i < RUN ? n : i + RUN;
        if (all) for (unsigned k = i; k < stop; ++k)
            if (mask[k]) to[k] = over(vv_scale_pixel(color, mask[k]), to[k]);
        i = stop;
    }
}

static void shaded(uint32_t *restrict to, const uint8_t *restrict mask, unsigned n,
                   const VvSource *source, int x, int y) {
    enum { RUN = VV_SVG_RUN };
    uint32_t row[RUN];
    for (unsigned from = 0; from < n; from += RUN, to += RUN, mask += RUN) {
        const unsigned count = n - from < RUN ? n - from : RUN;
        unsigned any = 0;
        for (unsigned i = 0; i < count; ++i) any |= mask[i];
        if (!any) continue;
        vv_source_row(source, x + (int)from, y, count, row);
        for (unsigned i = 0; i < count; ++i) to[i] = over(vv_scale_pixel(row[i], mask[i]), to[i]);
    }
}

void vv_blend_source(VvSvg *c, VvBounds box, const uint8_t *mask, const VvSource *source) {
    const unsigned w = (unsigned)(box.right - box.left);
    for (int y = box.top; y < box.bottom; ++y, mask += w) {
        uint32_t *to = vv_layer_at(c->to, box.left, y);
        if (source->kind == VV_SOURCE_SOLID) solid(to, mask, w, source->solid);
        else shaded(to, mask, w, source, box.left, y);
    }
    c->to->touched = vv_bounds_join(c->to->touched, box);
}
