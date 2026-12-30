#include "filter.h"

static bool color(VvSlice *t, const VvStyle *s, VvGlow *out) {
    VvSlice word = vv_trim(*t);
    unsigned n = 0, open = 0;
    for (; n < word.n && (open || word.s[n] > ' '); ++n) {
        open += word.s[n] == '(';
        open -= open && word.s[n] == ')';
    }
    word.n = n;
    VividColor c;
    const VvInkKind kind = vv_svg_color(word, s, &c);
    if (!kind) return false;
    *out = (VvGlow){c, c.a, kind == VV_INK_COLOR};
    *t = vv_trim((VvSlice){word.s + n, (unsigned)(vv_end(*t) - word.s) - n});
    return true;
}

static bool size(VvSlice *t, const VvStyle *s, float *out) {
    VvSlice rest = *t;
    const VvSlice word = vv_word(&rest);
    if (!word.n || memchr(word.s, '%', word.n) || !vv_svg_length(word, s, VV_OF_ONE, out)) return false;
    *t = vv_trim(rest);
    return true;
}

static bool shadow(const VvFilter *f, VvSlice t, VvStep *step) {
    bool colored = color(&t, f->s, &step->glow);
    float deviation;
    if (!size(&t, f->s, &step->v[0]) || !size(&t, f->s, &step->v[1])) return false;
    if (size(&t, f->s, &deviation)) {
        if (deviation < 0) return false;
        step->v[2] = step->v[3] = deviation;
    }
    if (!colored && t.n) colored = color(&t, f->s, &step->glow);
    if (!colored) step->glow = (VvGlow){f->s->color, f->s->color.a, false};
    for (unsigned i = 0; i < 4; ++i) step->v[i] *= i % 2 ? f->sy : f->sx;
    return !t.n;
}

static bool amount(VvFunction function, VvSlice t, float *out) {
    *out = function == VV_HUE_ROTATE ? 0 : 1;
    if (!t.n) return true;
    if (function == VV_HUE_ROTATE) return (vv_is(t, "0") || t.s[t.n - 1] >= 'a') && vv_svg_angle(t, out);
    const char last = t.s[t.n - 1];
    if (last != '%' && last != '.' && !(last >= '0' && last <= '9')) return false;
    return vv_svg_length(t, &(VvStyle){0}, VV_OF_ONE, out) && *out >= 0;
}

static bool step_of(VvFilter *f, const VividRect *box, float out, VvStep step) {
    if (!box) return true;
    f->area = (VividRect){box->x - box->w * out, box->y - box->h * out, box->w * (1 + 2 * out),
        box->h * (1 + 2 * out)};
    f->whole = vv_fe_pixels(f->s->matrix, f->area);
    if (!vv_fe_add(f)) return false;
    VvStep *one = vv_fe_add(f);
    if (!one) return false;
    step.area = f->area;
    step.part = f->whole;
    *one = step;
    return true;
}

bool vv_fe_function(VvFilter *f, VvSlice name, VvSlice t, const VividRect *box, bool spreads) {
    static const char names[][12] = {"", "brightness", "contrast", "grayscale", "hue-rotate", "invert",
        "opacity", "saturate", "sepia"};
    VvStep step = {0};
    t = vv_trim(t);
    if (vv_is(name, "blur")) {
        step.tag = VV_FE_BLUR;
        if (t.n && (!size(&t, f->s, &step.v[0]) || t.n || step.v[0] < 0)) return false;
        step.v[1] = step.v[0] * f->sy;
        step.v[0] *= f->sx;
        return step_of(f, box, 0.5f, step);
    }
    if (vv_is(name, "drop-shadow")) {
        step.tag = VV_FE_SHADOW;
        return shadow(f, t, &step) && step_of(f, box, 0.5f, step);
    }
    step.tag = VV_FE_MATRIX;
    for (uint8_t i = 1; i <= VV_SEPIA; ++i) if (vv_is(name, names[i])) step.function = i;
    return step.function && amount((VvFunction)step.function, t, &step.v[0]) &&
        step_of(f, box, spreads ? 0.5f : 0.1f, step);
}
