#include "svg.h"

void vv_scratch_free(VvScratch *k) {
    vivid_path_free(k->path);
    free(k->lines.points);
    free(k->dashes.points);
    free(k->stroke.points);
    free(k->mask);
}

void vv_svg_include(VividRect *all, VividRect r) {
    const float right = fmaxf(all->x + all->w, r.x + r.w), bottom = fmaxf(all->y + all->h, r.y + r.h);
    if (all->w < 0) { *all = r; return; }
    all->x = fminf(all->x, r.x);
    all->y = fminf(all->y, r.y);
    all->w = right - all->x;
    all->h = bottom - all->y;
}

static unsigned dashes(const VvStyle *s, float scale, float *out) {
    VvSlice rest = s->dashes;
    float total = 0;
    unsigned n = 0;
    while (n < VV_SVG_DASHES) {
        const VvSlice word = vv_word(&rest);
        if (!word.n) break;
        if (!vv_svg_length(word, s, VV_OF_BOTH, &out[n]) || out[n] < 0) return 0;
        out[n] *= scale;
        total += out[n++];
    }
    return total > 0 && isfinite(total) ? n : 0;
}

static bool stroke(VvSvg *c, const VvStyle *s, float scale) {
    VvScratch *k = c->scratch;
    const VvPen pen = {s->width * scale, s->miter, (VvCap)s->cap, (VvJoin)s->join};
    float lengths[VV_SVG_DASHES];
    const unsigned n = s->dashes.n ? dashes(s, scale, lengths) : 0;
    k->dashes.count = k->stroke.count = 0;
    const VvOutline *lines = n && vv_dash(&k->lines, lengths, n, s->dash_offset * scale,
        &k->dashes) ? &k->dashes : &k->lines;
    return vv_spend(c->doc, (int64_t)lines->count * 60) && vv_stroke(lines, pen, &k->stroke) &&
           vv_spend(c->doc, (int64_t)k->stroke.count * 4);
}

static void spread(VvSvg *c, const VvOutline *o, bool even_odd, const VvStyle *s, VvSource *source) {
    c->crisp = s->crisp;
    vv_layer_paint(c, o, even_odd, source);
    c->crisp = false;
}

static void paint(VvSvg *c, const VvOutline *o, bool even_odd, const VvInk *ink, const VvStyle *s,
                  float alpha, const VividRect *box) {
    VvSource source;
    if (!vv_svg_source(c, ink, s, alpha, box, &source)) return;
    spread(c, o, even_odd, s, &source);
    vv_source_free(c, &source);
}

/* Flattened before it is turned or skewed, so a stroke keeps its shape under any transform. */
void vv_svg_ink(VvSvg *c, const VvStyle *s, const VividPath *path, const VividRect *whole) {
    VvScratch *k = c->scratch;
    VividRect box;
    if (!vv_path_bounds(path, &box)) return;
    if (c->measure) { vv_svg_include(c->measure, vv_map_box(s->matrix, box)); return; }
    const bool flat = !(box.w > 0) || !(box.h > 0);
    const bool filled = !flat && (c->clipping || s->fill.kind), stroked = !c->clipping &&
        s->stroke.kind && s->width > 0;
    const float scale = vv_matrix_scale(s->matrix);
    if ((!filled && !stroked) || !(scale > 0) || !(scale < 1e9f)) return;
    const float grow = stroked ? s->width * fmaxf(s->miter, 1.5f) : 0;
    const VvBounds seen = vv_bounds_around(vv_map_box(s->matrix, (VividRect){box.x - grow, box.y - grow,
        box.w + 2 * grow, box.h + 2 * grow}));
    const VvBounds shown = vv_bounds_overlap(seen, c->to->box);
    if (shown.right <= shown.left) return;

    k->lines.count = 0;
    if (!vv_spend(c->doc, (int64_t)path->value_count * 30) || !vv_flatten(path, scale, &k->lines)) return;
    VvMatrix m = s->matrix;
    m.a /= scale; m.b /= scale; m.c /= scale; m.d /= scale;
    const bool striped = stroked && stroke(c, s, scale);
    if (striped) vv_outline_transform(&k->stroke, m);
    if (filled) vv_outline_transform(&k->lines, m);
    if (c->clipping) {
        VvSource black;
        vv_source_solid(&black, (VividColor){0, 0, 0, 1}, 1);
        spread(c, &k->lines, s->clip_even_odd, s, &black);
        return;
    }
    const VividRect *bounds = whole ? whole : flat ? NULL : &box;
    for (unsigned pass = 0; pass < 2; ++pass) {
        if (pass == s->stroke_first && filled)
            paint(c, &k->lines, s->even_odd, &s->fill, s, s->alpha * s->fill_alpha, bounds);
        if (pass != s->stroke_first && striped)
            paint(c, &k->stroke, false, &s->stroke, s, s->alpha * s->stroke_alpha, bounds);
    }
}

void vv_svg_shape(VvSvg *c, unsigned node, const VvStyle *s) {
    VvScratch *k = c->scratch;
    if ((!c->measure && s->invisible) || (!k->path && !(k->path = vivid_path())) ||
            !vv_svg_outline(c, node, s, k->path)) return;
    vv_svg_marked(c, s, k->path);
}
