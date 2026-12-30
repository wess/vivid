#include "filter.h"

bool vv_fe_image(VvFilter *f, const VvStep *step, VvStage *out) {
    VvSvg inner = *f->c;
    VvSvgDoc *doc = inner.doc;
    if (!vv_stage_open(f, out)) return false;
    const VvSlice href = vv_svg_get(doc, step->node, VV_AT_HREF);
    const VvBounds corner = vv_fe_pixels(f->s->matrix, step->area);
    const unsigned node = href.n && *href.s == '#' ? vv_svg_find(doc, vv_reference(href)) : 0;
    VvScratch scratch = {0};
    VvStyle s = vv_svg_inherited(doc, node ? doc->nodes[node].parent : step->node);
    s.matrix = (VvMatrix){f->sx, 0, 0, f->sy, (float)corner.left, (float)corner.top};
    s.across = f->s->across;
    s.down = f->s->down;
    s.alpha = 1;
    s.invisible = !node && s.invisible;
    inner.to = &out->layer;
    inner.scratch = &scratch;
    inner.context = NULL;
    inner.clipping = false;
    inner.depth++;
    if (inner.depth < VV_SVG_DEPTH) {
        if (node) vv_svg_element(&inner, node, &s);
        else vv_svg_picture_in(&inner, step->node, &s, &(VividRect){0, 0, step->area.w, step->area.h});
    }
    vv_scratch_free(&scratch);
    f->c->colored = inner.colored;
    return *doc->work > 0;
}
