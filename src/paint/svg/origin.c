#include "svg.h"

static bool part(VvSlice t, const VvStyle *s, VvAxis axis, unsigned *side, float *out) {
    static const struct { char name[7]; uint8_t side; float at; } words[] = {
        {"center", 0, 0.5f}, {"left", 1, 0}, {"right", 1, 1}, {"top", 2, 0}, {"bottom", 2, 1}};
    for (unsigned i = 0; i < 5; ++i) {
        if (!vv_is(t, words[i].name)) continue;
        *side = words[i].side;
        *out = words[i].at * (axis == VV_OF_WIDTH ? s->across : s->down);
        return true;
    }
    *side = 0;
    return vv_svg_length(t, s, axis, out);
}

static bool origin(VvSlice t, const VvStyle *s, float *x, float *y) {
    VvSlice first = vv_word(&t), second = vv_word(&t);
    unsigned a, b = 0;
    if (!part(first, s, VV_OF_WIDTH, &a, x)) return false;
    *y = s->down / 2;
    if (second.n && !part(second, s, VV_OF_HEIGHT, &b, y)) return false;
    if (a != 2 && b != 1) return true;
    if (a == b) return false;
    if (!second.n) *x = s->across / 2; else part(second, s, VV_OF_WIDTH, &b, x);
    return part(first, s, VV_OF_HEIGHT, &a, y);
}

VvMatrix vv_svg_about(const VvSvgDoc *doc, VvSlice transform, VvSlice around, const VvStyle *s) {
    const VvMatrix m = vv_svg_transform(doc, transform);
    float x, y;
    if (!around.n || !origin(around, s, &x, &y)) return m;
    return vv_matrix(vv_matrix((VvMatrix){1, 0, 0, 1, x, y}, m), (VvMatrix){1, 0, 0, 1, -x, -y});
}

VvMatrix vv_svg_local(const VvSvgDoc *doc, unsigned node, VvSvgName name, const VvStyle *s) {
    unsigned from = 0;
    const VvSlice t = vv_svg_linked(doc, node, name, &from);
    if (!t.n) return VV_IDENTITY;
    const VvSlice around = doc->origins ? vv_svg_style(doc, from, &vv_svg_initial).origin : (VvSlice){0};
    return vv_svg_about(doc, t, around, s);
}
