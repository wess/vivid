#include "svg.h"

unsigned vv_svg_numbers(VvSlice t, float *out, unsigned count) {
    const char *s = t.s, *const end = vv_end(t);
    unsigned n = 0;
    while (n < count && vv_scan_to(&s, end, &out[n])) n++;
    return n;
}

static unsigned arguments(VvSlice t, float *out, unsigned count) {
    static const struct { char name[5]; float by; } units[] = {{"grad", 0.9f},
        {"rad", 57.29578f}, {"turn", 360}};
    const char *s = t.s, *const end = vv_end(t);
    unsigned n = 0;
    for (; n < count && vv_scan_to(&s, end, &out[n]); ++n) {
        const char *from = s;
        while (s < end && ((*s >= 'a' && *s <= 'z') || *s == '%')) s++;
        for (unsigned i = 0; i < 3 && s > from; ++i)
            if (vv_is((VvSlice){from, (unsigned)(s - from)}, units[i].name)) out[n] *= units[i].by;
    }
    return n;
}

bool vv_svg_angle(VvSlice t, float *out) { return arguments(t, out, 1) == 1 && isfinite(*out); }

VvMatrix vv_svg_transform(const VvSvgDoc *doc, VvSlice t) {
    VvMatrix m = VV_IDENTITY;
    if (!vv_spend(doc, (int64_t)t.n * 6)) return m;
    const char *s = t.s, *const end = vv_end(t);
    while (s < end) {
        const char *open = memchr(s, '(', (size_t)(end - s));
        const char *close = open ? memchr(open, ')', (size_t)(end - open)) : NULL;
        if (!close) break;
        VvSlice rest = {s, (unsigned)(open - s)};
        const VvSlice name = vv_word(&rest);
        float v[6] = {0};
        const unsigned n = arguments((VvSlice){open + 1, (unsigned)(close - open - 1)}, v, 6);
        const float a = v[0] * 3.14159265f / 180;
        if (vv_is(name, "matrix") && n == 6) m = vv_matrix(m, (VvMatrix){v[0], v[1], v[2], v[3], v[4], v[5]});
        else if (vv_is(name, "translate")) m = vv_matrix(m, (VvMatrix){1, 0, 0, 1, v[0], v[1]});
        else if (vv_is(name, "translateX")) m = vv_matrix(m, (VvMatrix){1, 0, 0, 1, v[0], 0});
        else if (vv_is(name, "translateY")) m = vv_matrix(m, (VvMatrix){1, 0, 0, 1, 0, v[0]});
        else if (vv_is(name, "scale") && n)
            m = vv_matrix(m, (VvMatrix){v[0], 0, 0, n > 1 ? v[1] : v[0], 0, 0});
        else if (vv_is(name, "rotate")) {
            m = vv_matrix(m, (VvMatrix){1, 0, 0, 1, v[1], v[2]});
            m = vv_matrix(m, (VvMatrix){cosf(a), sinf(a), -sinf(a), cosf(a), 0, 0});
            m = vv_matrix(m, (VvMatrix){1, 0, 0, 1, -v[1], -v[2]});
        } else if (vv_is(name, "skewX")) m = vv_matrix(m, (VvMatrix){1, 0, tanf(a), 1, 0, 0});
        else if (vv_is(name, "skewY")) m = vv_matrix(m, (VvMatrix){1, tanf(a), 0, 1, 0, 0});
        s = close + 1;
    }
    return m;
}

bool vv_svg_length(VvSlice t, const VvStyle *s, VvAxis axis, float *out) {
    static const struct { char name[3]; float by; } units[] = {
        {"px", 1}, {"pt", 96.0f / 72}, {"pc", 16}, {"mm", 96 / 25.4f}, {"cm", 96 / 2.54f}, {"in", 96}};
    const char *at = t.s;
    float v;
    if (!t.n || !vv_scan_to(&at, t.s + t.n, &v)) return false;
    const VvSlice unit = vv_trim((VvSlice){at, (unsigned)(t.s + t.n - at)});
    float by = 0;
    if (!unit.n) by = 1;
    else if (vv_is(unit, "%"))
        by = (axis == VV_OF_ONE ? 1 : axis == VV_OF_WIDTH ? s->across : axis == VV_OF_HEIGHT ? s->down :
              sqrtf((s->across * s->across + s->down * s->down) / 2)) / 100;
    else if (vv_is(unit, "em")) by = s->font;
    else if (vv_is(unit, "ex")) by = s->font / 2;
    else {
        for (unsigned i = 0; i < 6; ++i) if (vv_is(unit, units[i].name)) by = units[i].by;
        if (by == 0) return false;
    }
    *out = v * by;
    return isfinite(*out);
}

bool vv_svg_share(VvSlice t, float *out) {
    float v;
    if (!vv_svg_length(t, &(VvStyle){0}, VV_OF_ONE, &v)) return false;
    *out = vv_clamp(v, 0, 1);
    return true;
}
