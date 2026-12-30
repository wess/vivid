#include "svg.h"

typedef struct { VvSvg *c; VvLayer *layer; unsigned node; const VvStyle *s; } Cut;

static bool boxed(VvSvgDoc *doc, unsigned node, VvSvgName units, bool otherwise) {
    const VvSlice t = vv_svg_get(doc, node, units);
    return t.n ? vv_is(t, "objectBoundingBox") : otherwise;
}

static void children(const Cut *cut, unsigned from, VvStyle *own, VvLayer *shape, VividRect *trim) {
    VvSvg inner = *cut->c;
    const VvStyle *s = cut->s;
    inner.to = shape;
    inner.masking = true;
    inner.depth++;
    own->across = s->across;
    own->down = s->down;
    inner.doc->nodes[from].busy = true;
    vv_svg_children(&inner, from, own);
    if (trim) vv_layer_trim(&inner, shape, s->matrix, *trim);
    vv_svg_cut(&inner, shape, cut->node, s, own->clip, trim ? own->mask : (VvSlice){0});
    inner.doc->nodes[from].busy = false;
}

static bool clip(const Cut *cut, unsigned from) {
    VvSvgDoc *doc = cut->c->doc;
    VvStyle own = vv_svg_inherited(doc, from);
    VvLayer shape;
    VividRect box;
    own.matrix = vv_matrix(cut->s->matrix, vv_svg_about(doc, own.move, own.origin, cut->s));
    if (boxed(doc, from, VV_AT_CLIP_UNITS, false)) {
        if (!vv_svg_bounds(cut->c, cut->node, cut->s, &box)) return false;
        own.matrix = vv_matrix(own.matrix, vv_box_matrix(box));
    }
    if (!vv_layer_open(cut->c, cut->layer->touched, &shape)) return false;
    const bool clipping = cut->c->clipping;
    cut->c->clipping = true;
    children(cut, from, &own, &shape, NULL);
    cut->c->clipping = clipping;
    vv_layer_multiply(cut->c, cut->layer, &shape, false);
    vv_layer_close(cut->c, &shape);
    return true;
}

static bool mask(const Cut *cut, unsigned from) {
    VvSvg *c = cut->c;
    const VvStyle *s = cut->s;
    const bool share = boxed(c->doc, from, VV_AT_MASK_UNITS, true),
        inside = boxed(c->doc, from, VV_AT_MASK_CONTENT_UNITS, false);
    VvStyle own = vv_svg_inherited(c->doc, from);
    VvLayer shape;
    VividRect box;
    if ((share || inside) && !vv_svg_bounds(c, cut->node, s, &box)) return false;
    const float w = share ? 1 : s->across, h = share ? 1 : s->down;
#define GET(name, axis, otherwise) vv_svg_measure(c, from, name, s, share ? VV_OF_ONE : axis, otherwise)
    VividRect r = {GET(VV_AT_X, VV_OF_WIDTH, -0.1f * w), GET(VV_AT_Y, VV_OF_HEIGHT, -0.1f * h),
                   GET(VV_AT_WIDTH, VV_OF_WIDTH, 1.2f * w), GET(VV_AT_HEIGHT, VV_OF_HEIGHT, 1.2f * h)};
#undef GET
    if (!(r.w > 0) || !(r.h > 0)) return false;
    if (share) r = (VividRect){box.x + r.x * box.w, box.y + r.y * box.h, r.w * box.w, r.h * box.h};
    own.matrix = inside ? vv_matrix(s->matrix, vv_box_matrix(box)) : s->matrix;
    const VvBounds reach = vv_bounds_overlap(cut->layer->touched, vv_bounds_around(vv_map_box(s->matrix, r)));
    if (!vv_layer_open(c, reach, &shape)) return false;
    const bool clipping = c->clipping;
    c->clipping = false;
    children(cut, from, &own, &shape, &r);
    c->clipping = clipping;
    vv_layer_multiply(c, cut->layer, &shape, !own.alpha_mask);
    vv_layer_close(c, &shape);
    return true;
}

static void apply(const Cut *cut, VvSlice id, VvSvgTag tag) {
    const VvBounds t = cut->layer->touched;
    const unsigned from = t.right > t.left ? vv_svg_find(cut->c->doc, id) : 0;
    if (!from || cut->c->doc->nodes[from].busy || cut->c->depth >= VV_SVG_DEPTH ||
            !vv_spend(cut->c->doc, 100)) return;
    if (cut->c->doc->nodes[from].tag == tag && (tag == VV_SVG_CLIP ? clip : mask)(cut, from)) return;
    const VvLayer nothing = {0};
    vv_layer_multiply(cut->c, cut->layer, &nothing, false);
}

void vv_svg_cut(VvSvg *c, VvLayer *layer, unsigned node, const VvStyle *s, VvSlice clip_id, VvSlice mask_id) {
    VvLayer *to = c->to;
    const Cut cut = {c, layer, node, s};
    c->to = layer;
    if (clip_id.n) apply(&cut, clip_id, VV_SVG_CLIP);
    if (mask_id.n) apply(&cut, mask_id, VV_SVG_MASK);
    c->to = to;
}
