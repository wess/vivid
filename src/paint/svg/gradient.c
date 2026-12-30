#include "svg.h"

static unsigned holder(const VvSvgDoc *doc, unsigned node) {
    for (unsigned hop = 0; node && hop < VV_SVG_HOPS; ++hop) {
        if (doc->nodes[node].tag != VV_SVG_LINEAR && doc->nodes[node].tag != VV_SVG_RADIAL) return 0;
        for (unsigned i = doc->nodes[node].first; i && vv_spend(doc, 2); i = doc->nodes[i].next)
            if (doc->nodes[i].tag == VV_SVG_STOP) return node;
        node = vv_svg_find(doc, vv_reference(vv_svg_get(doc, node, VV_AT_HREF)));
    }
    return 0;
}

static bool stops(const VvSvgDoc *doc, unsigned node, VvSource *out) {
    node = holder(doc, node);
    if (!node) return false;
    const VvStyle base = vv_svg_inherited(doc, node);
    unsigned capacity = 0;
    float at = 0;
    for (unsigned i = doc->nodes[node].first; i && vv_spend(doc, 2); i = doc->nodes[i].next) {
        if (doc->nodes[i].tag != VV_SVG_STOP) continue;
        const VvStyle s = vv_svg_style(doc, i, &base);
        float offset;
        if (vv_svg_share(vv_svg_get(doc, i, VV_AT_OFFSET), &offset)) at = fmaxf(at, offset);
        if (!vv_spend(doc, 50) || !vv_reserve((void **)&out->stops, &capacity, (size_t)out->stop_count + 1,
                                              sizeof(*out->stops), VV_SVG_NODES)) return false;
        out->stops[out->stop_count++] = (VvStop){at, {s.stop.r, s.stop.g, s.stop.b, s.stop.a * s.stop_alpha}};
    }
    return out->stop_count > 0;
}

static float number(const VvSvgDoc *doc, unsigned node, VvSvgName name, const VvStyle *s,
                    VvAxis axis, float otherwise) {
    float v;
    return vv_svg_length(vv_svg_linked(doc, node, name, NULL), s, axis, &v) ? v : otherwise;
}

bool vv_svg_gradient(VvSvg *c, unsigned node, const VvStyle *s, const VividRect *box, VvSource *out) {
    const VvSvgDoc *doc = c->doc;
    const bool share = !vv_is(vv_svg_linked(doc, node, VV_AT_GRADIENT_UNITS, NULL), "userSpaceOnUse");
    const VvSlice spread = vv_svg_linked(doc, node, VV_AT_SPREAD, NULL);
    if ((share && !box) || !stops(doc, node, out)) return false;
    if (out->stop_count < 2) return true;
    VvMatrix to = share ? vv_matrix(s->matrix, vv_box_matrix(*box)) : s->matrix;
    to = vv_matrix(to, vv_svg_local(doc, node, VV_AT_GRADIENT_TRANSFORM, s));
    out->spread = vv_is(spread, "reflect") ? VV_SPREAD_REFLECT :
        vv_is(spread, "repeat") ? VV_SPREAD_REPEAT : VV_SPREAD_PAD;
    const VvAxis across = share ? VV_OF_ONE : VV_OF_WIDTH, down = share ? VV_OF_ONE : VV_OF_HEIGHT;
    const float w = share ? 1 : s->across, h = share ? 1 : s->down, both = sqrtf((w * w + h * h) / 2);
    if (doc->nodes[node].tag == VV_SVG_LINEAR) {
        const float x = number(doc, node, VV_AT_X1, s, across, 0),
            y = number(doc, node, VV_AT_Y1, s, down, 0);
        const float dx = number(doc, node, VV_AT_X2, s, across, w) - x,
            dy = number(doc, node, VV_AT_Y2, s, down, 0) - y;
        if (dx == 0 && dy == 0) return true;
        out->kind = VV_SOURCE_LINEAR;
        return vv_source_place(out, vv_matrix(to, (VvMatrix){dx, dy, -dy, dx, x, y}));
    }
    out->cx = number(doc, node, VV_AT_CX, s, across, w / 2);
    out->cy = number(doc, node, VV_AT_CY, s, down, h / 2);
    out->r = number(doc, node, VV_AT_R, s, share ? VV_OF_ONE : VV_OF_BOTH, both / 2);
    out->fx = number(doc, node, VV_AT_FX, s, across, out->cx);
    out->fy = number(doc, node, VV_AT_FY, s, down, out->cy);
    out->fr = fmaxf(0, number(doc, node, VV_AT_FR, s, share ? VV_OF_ONE : VV_OF_BOTH, 0));
    if (!(out->r > 0)) return true;
    out->kind = VV_SOURCE_RADIAL;
    return vv_source_place(out, to);
}
