#include "../kit.h"

static const float enough = 4.62f;
static const VividColor black = {0, 0, 0, 1}, white = {1, 1, 1, 1};

static float linear(float v) { return v * (v * (v * 0.305306011f + 0.682171111f) + 0.012522878f); }

static float bright(VividColor c) {
    return 0.2126f * linear(c.r) + 0.7152f * linear(c.g) + 0.0722f * linear(c.b);
}

static bool reads(float ink, float low, float high) {
    if (ink > high) return ink + 0.05f >= enough * (high + 0.05f);
    return ink < low && low + 0.05f >= enough * (ink + 0.05f);
}

VividColor vv_legible(VividColor ink, const VividColor *grounds, unsigned count) {
    float low = 1, high = 0;
    for (unsigned i = 0; i < count; ++i) {
        const float v = bright(grounds[i]);
        low = fminf(low, v);
        high = fmaxf(high, v);
    }
    if (ink.a < 1 || reads(bright(ink), low, high)) return ink;
    const VividColor strong = (low + 0.05f) * (high + 0.05f) > 0.0525f ? black : white;
    float near = 0, far = 1;
    for (unsigned i = 0; i < 6; ++i) {
        const float middle = (near + far) / 2;
        if (reads(bright(vivid_mix(ink, strong, middle)), low, high)) far = middle;
        else near = middle;
    }
    return vivid_mix(ink, strong, far);
}

VividColor vv_over(VividColor top, VividColor below) { return vivid_mix(below, vivid_alpha(top, 1), top.a); }
static bool same(VividColor a, VividColor b) { return !memcmp(&a, &b, sizeof(a)); }

VvSurface vv_legible_surface(const VividTheme *t, VvSurface s) {
    if (s.fill.a >= 1 && (same(s.ink, black) || same(s.ink, white))) {
        s.fill = vv_legible(s.fill, &s.ink, 1);
        s.hover = vv_legible(s.hover, &s.ink, 1);
        return s;
    }
    const VividColor grounds[] = {vv_over(s.fill, t->body), vv_over(s.fill, t->surface),
        vv_over(s.hover, t->body), vv_over(s.hover, t->surface)};
    const bool lined = same(s.border, s.ink);
    s.ink = vv_legible(s.ink, grounds, 4);
    if (lined) s.border = s.ink;
    return s;
}
