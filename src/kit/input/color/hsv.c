#include "color.h"

VvHsv vv_hsv(VividColor c, VvHsv before) {
    const float r = vv_clamp(c.r, 0, 1), g = vv_clamp(c.g, 0, 1), b = vv_clamp(c.b, 0, 1);
    const float high = fmaxf(r, fmaxf(g, b)), low = fminf(r, fminf(g, b)), range = high - low;
    VvHsv s = {before.h, before.s, high, vv_clamp(c.a, 0, 1)};
    if (high > 0) s.s = range / high;
    if (!(range > 0)) return s;
    s.h = high == r ? (g - b) / range : high == g ? 2 + (b - r) / range : 4 + (r - g) / range;
    s.h = (s.h < 0 ? s.h + 6 : s.h) / 6;
    return s;
}

VividColor vv_hsv_color(VvHsv s) {
    const float h = s.h * 6, part = h - floorf(h), low = s.v * (1 - s.s);
    const float down = s.v * (1 - s.s * part), up = s.v * (1 - s.s * (1 - part));
    switch ((int)h % 6) {
        case 0: return (VividColor){s.v, up, low, s.a};
        case 1: return (VividColor){down, s.v, low, s.a};
        case 2: return (VividColor){low, s.v, up, s.a};
        case 3: return (VividColor){low, down, s.v, s.a};
        case 4: return (VividColor){up, low, s.v, s.a};
        default: return (VividColor){s.v, low, down, s.a};
    }
}

static unsigned byte(float v) { return (unsigned)(vv_clamp(isfinite(v) ? v : 0, 0, 1) * 255 + 0.5f); }

bool vv_color_same(VividColor a, VividColor b) {
    return byte(a.r) == byte(b.r) && byte(a.g) == byte(b.g) && byte(a.b) == byte(b.b) &&
        byte(a.a) == byte(b.a);
}

void vv_hex(char out[10], VividColor c, bool alpha) {
    if (alpha) snprintf(out, 10, "#%02x%02x%02x%02x", byte(c.r), byte(c.g), byte(c.b), byte(c.a));
    else snprintf(out, 10, "#%02x%02x%02x", byte(c.r), byte(c.g), byte(c.b));
}
