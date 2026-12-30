#include "svg.h"

static bool shape(VvSvgTag tag) {
    return tag == VV_SVG_PATH || tag == VV_SVG_RECT || tag == VV_SVG_CIRCLE || tag == VV_SVG_ELLIPSE ||
           tag == VV_SVG_LINE || tag == VV_SVG_POLYGON || tag == VV_SVG_POLYLINE;
}

void vv_svg_children(VvSvg *c, unsigned node, const VvStyle *s) {
    for (unsigned i = c->doc->nodes[node].first; i && *c->doc->work > 0; i = c->doc->nodes[i].next)
        vv_svg_element(c, i, s);
}

static void first(VvSvg *c, unsigned node, const VvStyle *s) {
    unsigned i = c->doc->nodes[node].first;
    while (i && vv_spend(c->doc, 50) && !vv_svg_fits(c->doc, i)) i = c->doc->nodes[i].next;
    if (i) vv_svg_element(c, i, s);
}

static void svg_use(VvSvg *c, unsigned node, const VvStyle *s) {
    const unsigned target = vv_svg_find(c->doc, vv_reference(vv_svg_get(c->doc, node, VV_AT_HREF)));
    if (!target || (c->clipping && !shape((VvSvgTag)c->doc->nodes[target].tag) &&
            c->doc->nodes[target].tag != VV_SVG_TEXT)) return;
    const VvContext *const around = c->context;
    VvContext context;
    if (c->doc->contexts && !c->measure) {
        VividRect box = {0};
        const bool boxed = (s->fill.kind == VV_INK_LINK || s->stroke.kind == VV_INK_LINK) &&
            vv_svg_bounds(c, node, s, &box);
        context = vv_svg_context(c, s, s->matrix, boxed ? &box : NULL);
        c->context = &context;
    }
    const unsigned referred = c->referred;
    const float wide = c->wide, high = c->high;
    c->referred = target;
    c->wide = vv_svg_measure(c, node, VV_AT_WIDTH, s, VV_OF_WIDTH, -1);
    c->high = vv_svg_measure(c, node, VV_AT_HEIGHT, s, VV_OF_HEIGHT, -1);
    vv_svg_element(c, target, s);
    c->context = around;
    c->referred = referred;
    c->wide = wide;
    c->high = high;
}

void vv_svg_contents(VvSvg *c, unsigned node, const VvStyle *s) {
    const VvSvgTag tag = (VvSvgTag)c->doc->nodes[node].tag;
    if (shape(tag)) vv_svg_shape(c, node, s);
    else if (tag == VV_SVG_IMAGE) vv_svg_image(c, node, s);
    else if (tag == VV_SVG_TEXT) vv_svg_text(c, node, s);
    else if (tag == VV_SVG_USE) svg_use(c, node, s);
    else if (tag == VV_SVG_SWITCH) first(c, node, s);
    else if (tag == VV_SVG_SVG || tag == VV_SVG_SYMBOL) vv_svg_port(c, node, s);
    else vv_svg_children(c, node, s);
}

bool vv_svg_bounds(VvSvg *c, unsigned node, const VvStyle *s, VividRect *out) {
    VvSvg inner = *c;
    VvStyle own = *s;
    own.matrix = VV_IDENTITY;
    *out = (VividRect){0, 0, -1, -1};
    inner.measure = out;
    vv_svg_contents(&inner, node, &own);
    return out->w > 0 && out->h > 0;
}

static bool single(VvSvgTag tag, const VvStyle *s) {
    return tag == VV_SVG_IMAGE ||
        (shape(tag) && !vv_has_markers(s) && (!s->fill.kind || !s->stroke.kind || !(s->width > 0)));
}

static void apart(VvSvg *c, unsigned node, VvStyle *s) {
    VvLayer *to = c->to, layer;
    const VvSvgTag tag = (VvSvgTag)c->doc->nodes[node].tag;
    const float alpha = s->alpha;
    if (shape(tag) || tag == VV_SVG_IMAGE) s->alpha = 1;
    if (s->filter.n) { if (!vv_svg_filter(c, node, s, &layer)) return; }
    else if (!vv_layer_open(c, to->box, &layer)) return;
    c->to = &layer;
    if (!s->filter.n) vv_svg_contents(c, node, s);
    vv_svg_cut(c, &layer, node, s, s->clip, s->mask);
    c->to = to;
    vv_layer_mix(c, &layer, alpha, s->blend);
    vv_layer_close(c, &layer);
}

void vv_svg_element(VvSvg *c, unsigned node, const VvStyle *parent) {
    VvSvgNode *n = &c->doc->nodes[node];
    const VvSvgTag tag = (VvSvgTag)n->tag;
    const bool drawn = shape(tag) || tag == VV_SVG_G || tag == VV_SVG_USE || tag == VV_SVG_SVG ||
        tag == VV_SVG_A || tag == VV_SVG_IMAGE || tag == VV_SVG_SWITCH || tag == VV_SVG_TEXT ||
        (tag == VV_SVG_SYMBOL && c->referred == node);
    if (!drawn || n->busy || c->depth >= VV_SVG_DEPTH || !vv_spend(c->doc, 100)) return;
    if (c->clipping && !shape(tag) && tag != VV_SVG_USE && tag != VV_SVG_TEXT) return;
    if (!vv_svg_fits(c->doc, node)) return;
    VvStyle s = vv_svg_style(c->doc, node, parent);
    if (c->clipping) { s.mask = s.filter = (VvSlice){0}; s.alpha = 1; s.blend = 0; s.isolate = false; }
    if (s.hidden || !(s.alpha > 0) || !(fabsf(s.matrix.a * s.matrix.d - s.matrix.b * s.matrix.c) > 0)) return;
    if (tag == VV_SVG_USE) {
        const float x = vv_svg_measure(c, node, VV_AT_X, &s, VV_OF_WIDTH, 0),
            y = vv_svg_measure(c, node, VV_AT_Y, &s, VV_OF_HEIGHT, 0);
        s.matrix = vv_matrix(s.matrix, (VvMatrix){1, 0, 0, 1, x, y});
    }
    n->busy = true;
    c->depth++;
    const bool whole = s.clip.n || s.mask.n || s.filter.n || s.blend || s.isolate;
    if (c->measure || (!whole && (s.alpha >= 1 || single(tag, &s)))) vv_svg_contents(c, node, &s);
    else apart(c, node, &s);
    c->depth--;
    n->busy = false;
}

void vv_svg_draw(VvSvg *c, VvMatrix m, float w, float h) {
    VvStyle s = vv_svg_initial;
    s.matrix = m;
    s.across = w;
    s.down = h;
    c->referred = 1;
    c->wide = w;
    c->high = h;
    vv_svg_element(c, 1, &s);
}
