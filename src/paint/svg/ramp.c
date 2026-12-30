#include "svg.h"

static uint32_t color(const VvSource *s, float t, unsigned *hint) {
    const VvStop *stops = s->stops;
    const unsigned last = s->stop_count - 1;
    unsigned i = *hint;
    if (!(t >= stops[i].at && (i == last || t < stops[i + 1].at))) {
        unsigned low = 0, high = last;
        while (low < high) {
            const unsigned middle = (low + high + 1) / 2;
            if (stops[middle].at <= t) low = middle; else high = middle - 1;
        }
        *hint = i = low;
    }
    const VvStop *a = &stops[i], *b = &stops[i < last ? i + 1 : i];
    const float k = t > a->at && b->at > a->at ? (t - a->at) / (b->at - a->at) : 0;
    const float alpha = (a->color[3] + (b->color[3] - a->color[3]) * k) * 255;
    uint8_t out[4];
    for (unsigned n = 0; n < 3; ++n)
        out[n] = (uint8_t)((a->color[n] + (b->color[n] - a->color[n]) * k) * alpha + 0.5f);
    out[3] = (uint8_t)(alpha + 0.5f);
    return vv_pack_pixel(out);
}

static bool circle(const VvSource *s, float x, float y, float *t) {
    const float cx = s->cx - s->fx, cy = s->cy - s->fy, r = s->r - s->fr;
    const float px = x - s->fx, py = y - s->fy;
    if (cx == 0 && cy == 0 && s->fr == 0) { *t = sqrtf(px * px + py * py) / r; return true; }
    const float a = cx * cx + cy * cy - r * r, b = px * cx + py * cy + s->fr * r,
        c = px * px + py * py - s->fr * s->fr;
    if (fabsf(a) < 1e-6f * r * r) {
        *t = c / (2 * b);
        return b != 0 && s->fr + *t * r >= 0;
    }
    const float d = b * b - a * c;
    if (!(d >= 0)) return false;
    const float root = sqrtf(d), one = (b + root) / a, two = (b - root) / a;
    *t = fmaxf(one, two);
    if (s->fr + *t * r >= 0) return true;
    *t = fminf(one, two);
    return s->fr + *t * r >= 0;
}

enum { STEPS = 4096 };

void vv_gradient_table(VvSource *s) {
    const bool radial = s->kind == VV_SOURCE_RADIAL;
    if (s->table || !(radial || s->kind == VV_SOURCE_LINEAR)) return;
    if (!(hypotf(s->from.a, s->from.c) * (float)STEPS * 2 > (radial ? s->r : 1))) return;
    s->table = malloc((STEPS + 1) * sizeof(*s->table));
    unsigned hint = 0;
    for (unsigned i = 0; s->table && i <= STEPS; ++i) s->table[i] = color(s, (float)i / (float)STEPS, &hint);
}

static void places(const VvSource *s, int x, int y, unsigned count, float *t) {
    const VvMatrix m = s->from;
    const float px = (float)x + 0.5f, py = (float)y + 0.5f, u = m.c * py + m.e, v = m.d * py + m.f;
    if (s->kind == VV_SOURCE_LINEAR) for (unsigned i = 0; i < count; ++i) t[i] = m.a * (px + (float)i) + u;
    else for (unsigned i = 0; i < count; ++i) {
        const float at = px + (float)i;
        if (!circle(s, m.a * at + u, m.b * at + v, &t[i])) t[i] = NAN;
    }
    if (s->spread == VV_SPREAD_REPEAT) for (unsigned i = 0; i < count; ++i) t[i] -= vv_floor(t[i]);
    if (s->spread == VV_SPREAD_REFLECT) for (unsigned i = 0; i < count; ++i) {
        const float half = t[i] / 2 - vv_floor(t[i] / 2);
        t[i] = half > 0.5f ? 2 - 2 * half : 2 * half;
    }
}

void vv_gradient_row(const VvSource *s, int x, int y, unsigned count, uint32_t *out) {
    float t[VV_SVG_RUN];
    unsigned hint = 0;
    places(s, x, y, count, t);
    for (unsigned i = 0; i < count; ++i) {
        const float at = vv_clamp(t[i], 0, 1);
        if (isnan(t[i])) out[i] = 0;
        else out[i] = s->table ? s->table[(unsigned)(at * (float)STEPS + 0.5f)] : color(s, at, &hint);
    }
}
