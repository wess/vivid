#include "svg.h"

float vv_svg_measure(const VvSvg *c, unsigned node, VvSvgName name, const VvStyle *s,
                     VvAxis axis, float otherwise) {
    float v;
    return vv_svg_length(vv_svg_get(c->doc, node, name), s, axis, &v) ? v : otherwise;
}

bool vv_svg_box(VvSlice text, VividRect *out) {
    float v[4];
    if (!text.n || vv_svg_numbers(text, v, 4) < 4 || !(v[2] > 0) || !(v[3] > 0)) return false;
    *out = (VividRect){v[0], v[1], v[2], v[3]};
    return true;
}

VvMatrix vv_svg_fit(VividRect box, VvSlice aspect, VividRect into) {
    float x = into.w / box.w, y = into.h / box.h, left = 0.5f, top = 0.5f;
    VvSlice align = vv_word(&aspect);
    if (vv_is(align, "defer")) align = vv_word(&aspect);
    if (align.n == 8 && align.s[0] == 'x') {
        left = align.s[3] == 'n' ? 0 : align.s[3] == 'x' ? 1 : 0.5f;
        top = align.s[7] == 'n' ? 0 : align.s[7] == 'x' ? 1 : 0.5f;
    }
    if (!vv_is(align, "none")) x = y = vv_is(vv_word(&aspect), "slice") ? fmaxf(x, y) : fminf(x, y);
    return (VvMatrix){x, 0, 0, y, into.x + (into.w - box.w * x) * left - box.x * x,
                      into.y + (into.h - box.h * y) * top - box.y * y};
}

VvMatrix vv_box_matrix(VividRect r) { return (VvMatrix){r.w, 0, 0, r.h, r.x, r.y}; }

VividRect vv_map_box(VvMatrix m, VividRect r) {
    const float x = m.a * r.x + m.c * r.y + m.e, y = m.b * r.x + m.d * r.y + m.f;
    const float ax = m.a * r.w, ay = m.b * r.w, bx = m.c * r.h, by = m.d * r.h;
    return (VividRect){x + fminf(ax, 0) + fminf(bx, 0), y + fminf(ay, 0) + fminf(by, 0),
                       fabsf(ax) + fabsf(bx), fabsf(ay) + fabsf(by)};
}

VvBounds vv_bounds_overlap(VvBounds a, VvBounds b) {
    const VvBounds r = {a.left > b.left ? a.left : b.left, a.top > b.top ? a.top : b.top,
                        a.right < b.right ? a.right : b.right, a.bottom < b.bottom ? a.bottom : b.bottom};
    return r.right > r.left && r.bottom > r.top ? r : (VvBounds){0};
}

VvBounds vv_bounds_join(VvBounds a, VvBounds b) {
    if (a.right <= a.left || a.bottom <= a.top) return b;
    if (b.right <= b.left || b.bottom <= b.top) return a;
    return (VvBounds){a.left < b.left ? a.left : b.left, a.top < b.top ? a.top : b.top,
                      a.right > b.right ? a.right : b.right, a.bottom > b.bottom ? a.bottom : b.bottom};
}

VvBounds vv_bounds_around(VividRect r) {
    const float edge = 1e6f;
    return (VvBounds){(int)floorf(vv_clamp(r.x, -edge, edge)), (int)floorf(vv_clamp(r.y, -edge, edge)),
        (int)ceilf(vv_clamp(r.x + r.w, -edge, edge)), (int)ceilf(vv_clamp(r.y + r.h, -edge, edge))};
}
