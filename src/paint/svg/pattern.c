#include "svg.h"

enum { SIDE = 4096 };

static unsigned holder(const VvSvgDoc *doc, unsigned node) {
    for (unsigned hop = 0; node && hop < VV_SVG_HOPS && doc->nodes[node].tag == VV_SVG_PATTERN; ++hop) {
        if (doc->nodes[node].first) return node;
        node = vv_svg_find(doc, vv_reference(vv_svg_get(doc, node, VV_AT_HREF)));
    }
    return 0;
}

static float number(const VvSvgDoc *doc, unsigned node, VvSvgName name, const VvStyle *s, VvAxis axis) {
    float v;
    return vv_svg_length(vv_svg_linked(doc, node, name, NULL), s, axis, &v) ? v : 0;
}

bool vv_svg_pattern(VvSvg *c, unsigned node, const VvStyle *s, const VividRect *box, VvSource *out) {
    VvSvgDoc *doc = c->doc;
    const unsigned from = holder(doc, node);
    const bool share = !vv_is(vv_svg_linked(doc, node, VV_AT_PATTERN_UNITS, NULL), "userSpaceOnUse");
    const bool inside = vv_is(vv_svg_linked(doc, node, VV_AT_PATTERN_CONTENT_UNITS, NULL),
        "objectBoundingBox");
    if (!from || doc->nodes[from].busy || c->depth >= VV_SVG_DEPTH || ((share || inside) && !box))
        return false;
    const VvAxis across = share ? VV_OF_ONE : VV_OF_WIDTH, down = share ? VV_OF_ONE : VV_OF_HEIGHT;
    VividRect r = {number(doc, node, VV_AT_X, s, across), number(doc, node, VV_AT_Y, s, down),
                   number(doc, node, VV_AT_WIDTH, s, across), number(doc, node, VV_AT_HEIGHT, s, down)}, view;
    if (share) r = (VividRect){box->x + r.x * box->w, box->y + r.y * box->h, r.w * box->w, r.h * box->h};
    const VvMatrix to = vv_matrix(s->matrix, vv_svg_local(doc, node, VV_AT_PATTERN_TRANSFORM, s));
    if (!(r.w > 0) || !(r.h > 0)) return false;
    const float w = roundf(vv_clamp(r.w * hypotf(to.a, to.b), 1, SIDE)),
        h = roundf(vv_clamp(r.h * hypotf(to.c, to.d), 1, SIDE));

    VvStyle own = vv_svg_inherited(doc, from);
    own.across = s->across;
    own.down = s->down;
    own.matrix = (VvMatrix){w / r.w, 0, 0, h / r.h, 0, 0};
    if (vv_svg_box(vv_svg_linked(doc, node, VV_AT_VIEW_BOX, NULL), &view)) {
        own.matrix = vv_matrix(own.matrix, vv_svg_fit(view, vv_svg_linked(doc, node, VV_AT_ASPECT, NULL),
            (VividRect){0, 0, r.w, r.h}));
        own.across = view.w;
        own.down = view.h;
    } else if (inside) own.matrix = vv_matrix(own.matrix, (VvMatrix){box->w, 0, 0, box->h, 0, 0});

    VvScratch scratch = {0};
    VvSvg inner = *c;
    inner.to = NULL;
    if (!vv_layer_open(&inner, (VvBounds){0, 0, (int)w, (int)h}, &out->tile)) return false;
    inner.to = &out->tile;
    inner.scratch = &scratch;
    inner.masking = true;
    inner.clipping = false;
    inner.depth++;
    doc->nodes[from].busy = true;
    vv_svg_children(&inner, from, &own);
    doc->nodes[from].busy = false;
    vv_scratch_free(&scratch);

    out->kind = VV_SOURCE_PIXELS;
    out->spread = VV_SPREAD_REPEAT;
    out->pixels = out->tile.pixels;
    out->width = (unsigned)w;
    out->height = (unsigned)h;
    return vv_source_place(out, vv_matrix(to, (VvMatrix){r.w / w, 0, 0, r.h / h, r.x, r.y}));
}
