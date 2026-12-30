#include "svg.h"

typedef float (*Mix)(float s, float sa, float d, float da);

static float rest(float s, float sa, float d, float da) { return s * (1 - da) + d * (1 - sa); }
static float multiply(float s, float sa, float d, float da) { return rest(s, sa, d, da) + s * d; }
static float screen(float s, float sa, float d, float da) { (void)sa; (void)da; return s + d - s * d; }
static float darken(float s, float sa, float d, float da) { return s + d - fmaxf(s * da, d * sa); }
static float lighten(float s, float sa, float d, float da) { return s + d - fminf(s * da, d * sa); }
static float difference(float s, float sa, float d, float da) { return s + d - 2 * fminf(s * da, d * sa); }
static float exclusion(float s, float sa, float d, float da) { (void)sa; (void)da; return s + d - 2 * s * d; }
static float hard(float s, float sa, float d, float da) {
    return rest(s, sa, d, da) + (2 * s <= sa ? 2 * s * d : sa * da - 2 * (da - d) * (sa - s));
}

static float overlay(float s, float sa, float d, float da) { return hard(d, da, s, sa); }
static float dodge(float s, float sa, float d, float da) {
    const float most = sa * da, got = d <= 0 ? 0 : s >= sa ? most : fminf(most, d * sa * sa / (sa - s));
    return rest(s, sa, d, da) + got;
}

static float burn(float s, float sa, float d, float da) {
    const float most = sa * da, gone = d >= da ? 0 : s <= 0 ? most : fminf(most, (da - d) * sa * sa / s);
    return rest(s, sa, d, da) + most - gone;
}

static float soft(float s, float sa, float d, float da) {
    const float m = da > 0 ? d / da : 0, twice = 2 * s - sa;
    if (twice <= 0) return d * (sa + twice * (1 - m)) + rest(s, sa, d, da);
    const float up = 4 * d <= da ? ((16 * m - 12) * m + 3) * m : sqrtf(m) - m;
    return d * sa + da * twice * up + rest(s, sa, d, da);
}

static float bright(const float c[3]) { return c[0] * 0.30f + c[1] * 0.59f + c[2] * 0.11f; }

static float spread(const float c[3]) {
    return fmaxf(c[0], fmaxf(c[1], c[2])) - fminf(c[0], fminf(c[1], c[2]));
}

static void saturate(float c[3], float to) {
    const float low = fminf(c[0], fminf(c[1], c[2])), range = spread(c);
    for (unsigned i = 0; i < 3; ++i) c[i] = range > 0 ? (c[i] - low) * to / range : 0;
}

static void brighten(float c[3], float to, float alpha) {
    const float by = to - bright(c);
    for (unsigned i = 0; i < 3; ++i) c[i] += by;
    const float l = bright(c), low = fminf(c[0], fminf(c[1], c[2])), high = fmaxf(c[0], fmaxf(c[1], c[2]));
    for (unsigned i = 0; i < 3 && low < 0 && l > low; ++i) c[i] = l + (c[i] - l) * l / (l - low);
    for (unsigned i = 0; i < 3 && high > alpha && high > l; ++i)
        c[i] = l + (c[i] - l) * (alpha - l) / (high - l);
}

enum { HUE = 12, SATURATION, COLOR, LUMINOSITY };

static void together(unsigned mode, const float s[4], const float d[4], float out[3]) {
    const bool below = mode == SATURATION || mode == LUMINOSITY;
    const float *from = below ? d : s, by = below ? s[3] : d[3];
    float c[3] = {from[0] * by, from[1] * by, from[2] * by};
    if (mode == HUE) saturate(c, spread(d) * s[3]);
    if (mode == SATURATION) saturate(c, spread(s) * d[3]);
    brighten(c, mode == LUMINOSITY ? bright(s) * d[3] : bright(d) * s[3], s[3] * d[3]);
    for (unsigned i = 0; i < 3; ++i) out[i] = rest(s[i], s[3], d[i], d[3]) + c[i];
}

uint32_t vv_mode_pixel(unsigned mode, uint32_t over, uint32_t below) {
    static const Mix mixes[] = {NULL, multiply, screen, overlay, darken, lighten, dodge, burn, hard, soft,
        difference, exclusion};
    if (!(over >> 24)) return below;
    if (!(below >> 24)) return over;
    float s[4], d[4], c[3];
    for (unsigned i = 0; i < 4; ++i) {
        s[i] = (float)(over >> i * 8 & 255) / 255;
        d[i] = (float)(below >> i * 8 & 255) / 255;
    }
    const float a = s[3] + d[3] - s[3] * d[3];
    if (mode >= HUE) together(mode, s, d, c);
    else for (unsigned i = 0; i < 3; ++i) c[i] = mixes[mode](s[i], s[3], d[i], d[3]);
    uint8_t out[4];
    for (unsigned i = 0; i < 3; ++i) out[i] = (uint8_t)(vv_clamp(c[i], 0, a) * 255 + 0.5f);
    out[3] = (uint8_t)(a * 255 + 0.5f);
    return vv_pack_pixel(out);
}

void vv_layer_mix(VvSvg *c, const VvLayer *layer, float alpha, unsigned mode) {
    if (!mode || mode > LUMINOSITY) { vv_layer_blend(c, layer, alpha); return; }
    const VvBounds t = vv_bounds_overlap(layer->touched, c->to->box);
    const uint32_t m = (uint32_t)(vv_clamp(alpha, 0, 1) * 255 + 0.5f);
    const int64_t area = (int64_t)(t.right - t.left) * (t.bottom - t.top);
    if (area <= 0 || !m || !vv_spend(c->doc, area * vv_mode_cost(mode))) return;
    for (int y = t.top; y < t.bottom; ++y) {
        uint32_t *to = vv_layer_at(c->to, t.left, y);
        const uint32_t *from = vv_layer_at(layer, t.left, y);
        for (int i = 0; i < t.right - t.left; ++i)
            to[i] = vv_mode_pixel(mode, vv_scale_pixel(from[i], m), to[i]);
    }
    c->to->touched = vv_bounds_join(c->to->touched, t);
}
