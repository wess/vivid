#include "filter.h"

typedef struct { VvFilter all[VV_FILTERS]; unsigned count; bool broken; } List;

static bool element(VvFilter *f, unsigned node, const VividRect *box) {
    const VvSvg *c = f->c;
    const VvSvgDoc *doc = c->doc;
    if (!node || doc->nodes[node].tag != VV_SVG_FILTER || doc->nodes[node].busy) return false;
    const bool share = !vv_is(vv_svg_get(doc, node, VV_AT_FILTER_UNITS), "userSpaceOnUse");
    const bool inside = vv_is(vv_svg_get(doc, node, VV_AT_PRIMITIVE_UNITS), "objectBoundingBox");
    if ((share || inside) && !box) return false;
    const VividRect in = share ? *box : (VividRect){0, 0, 1, 1};
    const float w = share ? 1 : f->s->across, h = share ? 1 : f->s->down;
#define GET(name, axis, otherwise) vv_svg_measure(c, node, name, f->s, share ? VV_OF_ONE : axis, otherwise)
    f->area = (VividRect){in.x + GET(VV_AT_X, VV_OF_WIDTH, -0.1f * w) * in.w,
        in.y + GET(VV_AT_Y, VV_OF_HEIGHT, -0.1f * h) * in.h, GET(VV_AT_WIDTH, VV_OF_WIDTH, 1.2f * w) * in.w,
        GET(VV_AT_HEIGHT, VV_OF_HEIGHT, 1.2f * h) * in.h};
#undef GET
    if (!(f->area.w > 0) || !(f->area.h > 0)) return false;
    f->whole = vv_fe_pixels(f->s->matrix, f->area);
    for (unsigned hop = 0; node && !doc->nodes[node].first; ++hop) {
        if (hop == VV_SVG_HOPS) return false;
        node = vv_svg_find(doc, vv_reference(vv_svg_get(doc, node, VV_AT_HREF)));
        if (doc->nodes[node].tag != VV_SVG_FILTER) return false;
    }
    return vv_fe_add(f) && vv_fe_read(f, node, inside ? box : NULL);
}

static bool spreads(VvSlice t) {
    for (unsigned i = 1; i < t.n; ++i)
        if (t.s[i] == '(' && (t.s[i - 1] == 'r' || t.s[i - 1] == 'w')) return true;
    return false;
}

static bool items(List *l, VvSvg *c, const VvStyle *s, VvSlice t, const VividRect *box) {
    const bool all = vv_spend(c->doc, t.n) && spreads(t);
    for (t = vv_trim(t); t.n && l->count < VV_FILTERS; t = vv_trim(t)) {
        const char *open = memchr(t.s, '(', t.n);
        const char *at = open;
        for (unsigned depth = 0; at && at < vv_end(t); ++at) {
            depth += *at == '(';
            depth -= *at == ')';
            if (!depth) break;
        }
        if (!at || at == vv_end(t) || !vv_spend(c->doc, 500 + (at - t.s) * 4)) return false;
        const VvSlice name = {t.s, (unsigned)(open - t.s)}, in = {open + 1, (unsigned)(at - open) - 1};
        VvFilter *f = &l->all[l->count++];
        *f = (VvFilter){.c = c, .s = s, .sx = hypotf(s->matrix.a, s->matrix.c),
            .sy = hypotf(s->matrix.b, s->matrix.d)};
        if (vv_is(name, "url")) {
            const VvSlice id = vv_reference((VvSlice){t.s, (unsigned)(at - t.s) + 1});
            if (!id.n) return false;
            if (!element(f, vv_svg_find(c->doc, id), box)) { l->broken = true; f->count = 0; }
        } else if (!vv_fe_function(f, name, in, box, all)) return false;
        if (!f->count) { free(f->steps); l->count--; }
        t = (VvSlice){at + 1, (unsigned)(vv_end(t) - at) - 1};
    }
    return true;
}

static void clear(List *l) {
    for (unsigned i = 0; i < l->count; ++i) free(l->all[i].steps);
    l->count = 0;
}

static bool chain(List *l, unsigned node, VvStage *out) {
    VvSvg *c = l->all[0].c;
    VvBounds shown = c->to->box;
    unsigned at = l->count;
    while (at && vv_wide(shown) > 0) {
        const VvBounds need = vv_fe_need(&l->all[--at], shown);
        if (vv_wide(l->all[at].reach) <= 0) { shown = (VvBounds){0}; at++; break; }
        shown = need;
    }
    if (at == l->count) return false;
    VvFilter *first = &l->all[at];
    if (!vv_stage_open(first, out)) return false;
    if (vv_wide(shown) > 0) {
        VvSvg inner = *c;
        VvStyle s = *first->s;
        inner.to = &out->layer;
        vv_svg_contents(&inner, node, &s);
        c->colored = inner.colored;
        vv_stage_crop(first, &out->layer, first->whole);
    }
    bool ok = vv_fe_run(first, out);
    for (unsigned i = at + 1; i < l->count && ok; ++i) {
        VvStage from = *out;
        ok = vv_stage_copy(&l->all[i], &from, out);
        vv_stage_close(&l->all[i], &from);
        if (ok) vv_stage_crop(&l->all[i], &out->layer, l->all[i].whole);
        ok = ok && vv_fe_run(&l->all[i], out);
    }
    return ok;
}

bool vv_svg_filter(VvSvg *c, unsigned node, const VvStyle *s, VvLayer *layer) {
    VividRect box;
    List l = {0};
    const VvSlice t = vv_trim(s->filter);
    const bool boxed = vv_svg_bounds(c, node, s, &box);
    if (!vv_is(t, "none") && !items(&l, c, s, t, boxed ? &box : NULL)) { clear(&l); l.broken = false; }
    if (!l.count) {
        if (l.broken || !vv_layer_open(c, c->to->box, layer)) return false;
        VvSvg inner = *c;
        inner.to = layer;
        vv_svg_contents(&inner, node, s);
        c->colored = inner.colored;
        return true;
    }
    VvStage out = {0};
    const bool ok = chain(&l, node, &out);
    if (!ok) vv_stage_close(&l.all[0], &out);
    clear(&l);
    *layer = out.layer;
    return ok;
}
