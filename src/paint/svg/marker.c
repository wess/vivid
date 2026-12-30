#include "svg.h"

typedef struct { float x, y; } Spot;
typedef struct { char kind; Spot before, a, b, to, start; } Segment;
typedef struct { const VividPath *path; const float *v; unsigned at; char last; Spot now, start; } Walk;

typedef struct {
    unsigned node;
    VvStyle own;
    VvMatrix inside;
    VividRect box;
    float angle;
    bool turns, reverses;
} Marker;

static Segment next(Walk *w) {
    const VividPath *p = w->path;
    Segment s = {.before = w->now, .to = w->now};
    for (; w->at < p->verb_count; ++w->at) {
        const uint8_t verb = p->verbs[w->at];
        if (verb == VV_CLOSE_PATH && w->last == 'Z') continue;
        if (verb != VV_MOVE_TO) break;
        w->now = w->start = (Spot){w->v[0], w->v[1]};
        w->v += 2;
        if (w->at + 1 == p->verb_count || p->verbs[w->at + 1] == VV_MOVE_TO) continue;
        w->at++;
        w->last = 'M';
        return (Segment){'M', s.before, w->now, w->now, w->now, w->start};
    }
    if (w->at >= p->verb_count) return s;
    if (w->last == 'Z') { w->last = 'M'; return (Segment){'M', w->now, w->now, w->now, w->now, w->start}; }
    const uint8_t verb = p->verbs[w->at++];
    const Spot *v = (const Spot *)(const void *)w->v;
    s = (Segment){'L', w->now, w->now, w->now, w->start, w->start};
    if (verb == VV_LINE_TO) s.to = v[0];
    else if (verb == VV_CUBIC_TO) { s.kind = 'C'; s.a = v[0]; s.b = v[1]; s.to = v[2]; }
    else if (verb == VV_QUAD_TO) {
        s.kind = 'C';
        s.a = (Spot){(w->now.x + v[0].x * 2) / 3, (w->now.y + v[0].y * 2) / 3};
        s.b = (Spot){(v[1].x + v[0].x * 2) / 3, (v[1].y + v[0].y * 2) / 3};
        s.to = v[1];
    } else s.kind = 'Z';
    w->v += verb == VV_LINE_TO ? 2 : verb == VV_QUAD_TO ? 4 : verb == VV_CUBIC_TO ? 6 : 0;
    w->now = s.to;
    w->last = s.kind;
    return s;
}

static bool close_to(float a, float b) { return fabsf(a - b) <= 5e-7f * fmaxf(fabsf(a), fabsf(b)); }
static bool same(Spot a, Spot b) { return close_to(a.x, b.x) && close_to(a.y, b.y); }

static float heading(Spot from, Spot to) {
    const float a = atan2f(to.y - from.y, to.x - from.x);
    return a < 0 ? a + 6.2831853f : a > 0 ? a : 0;
}

static float between(float in, float out) {
    const float half = (out - in) / 2;
    return in + half - (fabsf(half) > 1.5707963f ? 3.14159265f : 0);
}

static float corner(Spot before, Spot in, Spot at, Spot out, Spot after) {
    if (same(in, at)) return between(heading(before, at), heading(at, out));
    return between(heading(in, at), heading(at, same(at, out) ? after : out));
}

static float middle(const Segment *s, const Segment *n) {
    const bool curve = s->kind == 'C';
    if (n->kind == 'M') return curve && !same(s->b, s->to) ? heading(s->b, s->to) : heading(s->before, s->to);
    if (n->kind == 'Z' && s->kind != 'L') return heading(s->before, n->to);
    if (s->kind == 'M') return heading(s->to, n->kind == 'C' ? n->a : n->to);
    return corner(s->before, curve ? s->b : s->before, s->to, n->kind == 'C' ? n->a : n->to, n->to);
}

static float first(const Segment *s, const Segment *n) {
    if (n->kind == 'C') return heading(s->to, same(s->to, n->a) ? n->to : n->a);
    return n->kind == 'L' ? heading(s->to, n->to) : 0;
}

static float last(const Segment *p, const Segment *s) {
    if (s->kind == 'L') return heading(s->before, s->to);
    if (s->kind == 'C') return heading(same(s->b, s->to) ? s->a : s->b, s->to);
    if (p->kind == 'L') return heading(p->to, s->to);
    return p->kind == 'C' ? corner(p->to, p->b, p->to, s->to, s->to) : 0;
}

static bool prepare(VvSvg *c, const VvStyle *s, VvSlice id, Marker *m) {
    const VvSvgDoc *doc = c->doc;
    const unsigned node = m->node = vv_svg_find(doc, id);
    if (!node || doc->nodes[node].tag != VV_SVG_MARKER || doc->nodes[node].busy || c->depth >= VV_SVG_DEPTH)
        return false;
    m->own = vv_svg_inherited(doc, node);
    m->own.across = s->across;
    m->own.down = s->down;
    const float scale = vv_is(vv_svg_get(doc, node, VV_AT_MARKER_UNITS), "userSpaceOnUse") ? 1 : s->width;
    const float w = vv_svg_measure(c, node, VV_AT_MARKER_WIDTH, &m->own, VV_OF_WIDTH, 3);
    const float h = vv_svg_measure(c, node, VV_AT_MARKER_HEIGHT, &m->own, VV_OF_HEIGHT, 3);
    if (!(scale > 0) || !(w > 0) || !(h > 0)) return false;
    VvMatrix fit = {scale, 0, 0, scale, 0, 0};
    if (vv_svg_box(vv_svg_get(doc, node, VV_AT_VIEW_BOX), &m->box))
        fit = vv_svg_fit(m->box, vv_svg_get(doc, node, VV_AT_ASPECT), (VividRect){0, 0,
            w * scale, h * scale});
    else m->box = (VividRect){0, 0, w, h};
    m->inside = vv_matrix((VvMatrix){fit.a, 0, 0, fit.d, 0, 0}, (VvMatrix){1, 0, 0, 1,
        -vv_svg_measure(c, node, VV_AT_REF_X, &m->own, VV_OF_WIDTH, 0),
        -vv_svg_measure(c, node, VV_AT_REF_Y, &m->own, VV_OF_HEIGHT, 0)});
    const VvSlice orient = vv_svg_get(doc, node, VV_AT_ORIENT);
    m->reverses = vv_is(orient, "auto-start-reverse");
    m->turns = m->reverses || vv_is(orient, "auto");
    m->angle = 0;
    if (!m->turns && vv_svg_angle(orient, &m->angle)) m->angle *= 3.14159265f / 180;
    return true;
}

static void place(VvSvg *c, const VvStyle *s, Marker *m, Spot at, float angle) {
    VvStyle *own = &m->own;
    if (!m->turns) angle = m->angle;
    if (!vv_spend(c->doc, 100)) return;
    const VvMatrix to = {cosf(angle), sinf(angle), -sinf(angle), cosf(angle), at.x, at.y};
    own->matrix = vv_matrix(vv_matrix(s->matrix, to), m->inside);
    VvLayer *below = c->to, layer;
    if (c->measure || own->overflow) { vv_svg_children(c, m->node, own); return; }
    const VvBounds box = vv_bounds_overlap(vv_bounds_around(vv_map_box(own->matrix, m->box)), below->box);
    if (box.right <= box.left) return;
    if (vv_box_covers(own->matrix, m->box, below->box)) { vv_svg_children(c, m->node, own); return; }
    if (!vv_layer_open(c, box, &layer)) return;
    c->to = &layer;
    vv_svg_children(c, m->node, own);
    vv_layer_trim(c, &layer, own->matrix, m->box);
    c->to = below;
    vv_layer_blend(c, &layer, 1);
    vv_layer_close(c, &layer);
}

static void along(VvSvg *c, const VvStyle *s, const VividPath *path, Marker *m, unsigned kind) {
    Walk w = {.path = path, .v = path->values};
    Segment before = {0}, now = next(&w);
    if (!kind && now.kind == 'M') {
        const Segment n = next(&w);
        place(c, s, m, now.to, first(&now, &n) + (m->reverses ? 3.14159265f : 0));
        return;
    }
    for (unsigned i = 0; now.kind && vv_spend(c->doc, 20); ++i) {
        const Segment n = next(&w);
        if (kind == 1 && i && n.kind && now.kind != 'Z') place(c, s, m, now.to, middle(&now, &n));
        if (kind == 2 && i && !n.kind) place(c, s, m, now.to, last(&before, &now));
        before = now;
        now = n;
    }
}

static void markers(VvSvg *c, const VvStyle *s, const VividPath *path) {
    const VvSlice ids[] = {s->starts, s->middles, s->ends};
    VvScratch scratch = {0};
    VvSvg inner = *c;
    VividRect box;
    const bool boxed = vv_path_bounds(path, &box) && box.w > 0 && box.h > 0;
    const VvContext context = vv_svg_context(c, s, s->matrix, boxed ? &box : NULL);
    inner.scratch = &scratch;
    inner.context = &context;
    inner.depth++;
    for (unsigned kind = 0; kind < 3; ++kind) {
        Marker m;
        if (!ids[kind].n || !prepare(c, s, ids[kind], &m)) continue;
        c->doc->nodes[m.node].busy = true;
        along(&inner, s, path, &m, kind);
        c->doc->nodes[m.node].busy = false;
    }
    vv_scratch_free(&scratch);
    c->colored = inner.colored;
}

void vv_svg_marked(VvSvg *c, const VvStyle *s, const VividPath *path) {
    if (c->clipping || s->invisible || !vv_has_markers(s)) { vv_svg_ink(c, s, path, NULL); return; }
    if (s->late == 1 && !c->measure) {
        VvStyle one = *s;
        *(s->stroke_first ? &one.fill : &one.stroke) = (VvInk){0};
        vv_svg_ink(c, &one, path, NULL);
        markers(c, s, path);
        one = *s;
        *(s->stroke_first ? &one.stroke : &one.fill) = (VvInk){0};
        vv_svg_ink(c, &one, path, NULL);
        return;
    }
    if (!s->late) markers(c, s, path);
    vv_svg_ink(c, s, path, NULL);
    if (s->late) markers(c, s, path);
}
