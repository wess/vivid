#include "svg.h"

void vv_source_solid(VvSource *out, VividColor color, float alpha) {
    const float a = vv_clamp(color.a * alpha, 0, 1) * 255, c[4] = {color.r * a, color.g * a, color.b * a, a};
    uint8_t bytes[4];
    for (unsigned i = 0; i < 4; ++i) bytes[i] = (uint8_t)(vv_clamp(c[i], 0, a) + 0.5f);
    *out = (VvSource){.kind = VV_SOURCE_SOLID, .solid = vv_pack_pixel(bytes)};
}

bool vv_source_place(VvSource *out, VvMatrix to) { return vv_matrix_invert(to, &out->from); }

static bool plain(const VvInk *ink, uint8_t kind, const VvStyle *s, float alpha, VvSource *out) {
    if (kind == VV_INK_NONE) return false;
    vv_source_solid(out, kind == VV_INK_CURRENT ? s->color : ink->color, alpha);
    return true;
}

bool vv_svg_source(VvSvg *c, const VvInk *ink, const VvStyle *s, float alpha,
                   const VividRect *box, VvSource *out) {
    *out = (VvSource){0};
    if (!(alpha > 0) || !ink->kind) return false;
    if (ink->kind == VV_INK_CONTEXT_FILL || ink->kind == VV_INK_CONTEXT_STROKE)
        return vv_svg_borrowed(c, (VvInkKind)ink->kind, s, alpha, out);
    if (ink->kind != VV_INK_CURRENT && ink->kind != VV_INK_DEFAULT && !c->masking) c->colored = true;
    if (ink->kind != VV_INK_LINK) return plain(ink, ink->kind, s, alpha, out);
    const unsigned node = vv_svg_find(c->doc, ink->link);
    const VvSvgTag tag = node ? (VvSvgTag)c->doc->nodes[node].tag : VV_SVG_OTHER;
    if ((tag == VV_SVG_LINEAR || tag == VV_SVG_RADIAL) && vv_svg_gradient(c, node, s, box, out)) {
        for (unsigned i = 0; i < out->stop_count; ++i) out->stops[i].color[3] *= alpha;
        if (out->kind == VV_SOURCE_SOLID) {
            const float *v = out->stops[out->stop_count - 1].color;
            const VividColor color = {v[0], v[1], v[2], v[3]};
            vv_source_free(c, out);
            vv_source_solid(out, color, 1);
        }
        return true;
    }
    if (tag == VV_SVG_PATTERN && vv_svg_pattern(c, node, s, box, out)) {
        out->alpha = (uint32_t)(vv_clamp(alpha, 0, 1) * 255 + 0.5f);
        return true;
    }
    vv_source_free(c, out);
    if (node && tag != VV_SVG_LINEAR && tag != VV_SVG_RADIAL && tag != VV_SVG_PATTERN) return false;
    return plain(ink, ink->spare, s, alpha, out);
}

static uint8_t family(const VvSvgDoc *doc, unsigned node) {
    const uint8_t tag = doc->nodes[node].tag;
    return tag == VV_SVG_RADIAL ? VV_SVG_LINEAR : tag;
}

VvSlice vv_svg_linked(const VvSvgDoc *doc, unsigned node, VvSvgName name, unsigned *from) {
    const uint8_t kind = family(doc, node);
    for (unsigned hop = 0; node && hop < VV_SVG_HOPS && family(doc, node) == kind; ++hop) {
        const VvSlice value = vv_svg_get(doc, node, name);
        if (value.s) { if (from) *from = node; return value; }
        node = vv_svg_find(doc, vv_reference(vv_svg_get(doc, node, VV_AT_HREF)));
    }
    return (VvSlice){0};
}

void vv_source_free(VvSvg *c, VvSource *source) {
    free(source->stops);
    free(source->table);
    free(source->own);
    vv_layer_close(c, &source->tile);
    *source = (VvSource){0};
}

int64_t vv_source_cost(const VvSource *s) {
    if (s->kind == VV_SOURCE_PIXELS) return s->filter == VV_CUBIC_FILTER ? 18 : 11;
    int64_t cost = s->kind == VV_SOURCE_RADIAL ? 6 : 4;
    if (s->table) return cost / 2;
    for (unsigned n = s->stop_count; n > 4; n /= 2) cost += 2;
    return cost;
}

void vv_source_row(const VvSource *s, int x, int y, unsigned count, uint32_t *out) {
    if (s->kind == VV_SOURCE_PIXELS) vv_pixels_row(s, x, y, count, out);
    else vv_gradient_row(s, x, y, count, out);
}
