#include "svg.h"

const VvStyle vv_svg_initial = {
    .matrix = {1, 0, 0, 1, 0, 0}, .fill = {.kind = VV_INK_DEFAULT, .color = {0, 0, 0, 1}},
    .color = {0, 0, 0, 1}, .stop = {0, 0, 0, 1}, .width = 1, .miter = 4, .font = 12, .fill_alpha = 1,
    .stroke_alpha = 1, .alpha = 1, .stop_alpha = 1, .across = 100, .down = 100,
    .flood = {0, 0, 0, 1}, .light = {1, 1, 1, 1}, .flood_alpha = 1, .late = 2, .type = {.weight = 400},
};

static VvStyle child(const VvStyle *parent) {
    VvStyle s = *parent;
    s.clip = s.mask = (VvSlice){0};
    s.stop = vv_svg_initial.stop;
    s.alpha = s.stop_alpha = 1;
    s.hidden = s.overflow = s.alpha_mask = false;
    s.move = s.origin = s.filter = (VvSlice){0};
    s.flood = vv_svg_initial.flood;
    s.light = vv_svg_initial.light;
    s.back = (VividColor){0};
    s.flood_alpha = 1;
    s.blend = 0;
    s.isolate = s.flooded = false;
    s.type.drawn |= s.type.lines;
    s.type.lines = s.type.align = 0;
    s.type.shift = (VvSlice){0};
    return s;
}

static bool css(VvSlice t, VividColor *out) {
    char text[64];
    if (!t.n || t.n >= sizeof(text)) return false;
    memcpy(text, t.s, t.n);
    text[t.n] = 0;
    return vivid_css(text, out);
}

static bool current(VvSlice t) {
    static const char name[] = "currentcolor";
    if (t.n != sizeof(name) - 1) return false;
    for (unsigned i = 0; i < t.n; ++i) if ((t.s[i] | 32) != name[i]) return false;
    return true;
}

static bool plain(VvSlice t, uint8_t *kind, VividColor *color) {
    if (vv_is(t, "none")) *kind = VV_INK_NONE;
    else if (current(t)) *kind = VV_INK_CURRENT;
    else if (css(t, color)) *kind = VV_INK_COLOR;
    else return false;
    return true;
}

VvInkKind vv_svg_color(VvSlice t, const VvStyle *s, VividColor *out) {
    if (current(t)) { *out = s->color; return VV_INK_CURRENT; }
    return css(t, out) ? VV_INK_COLOR : VV_INK_NONE;
}

static void ink(VvInk *out, VvSlice t, VvInk otherwise) {
    VvInk next = {0};
    *out = otherwise;
    if (vv_is(t, "context-fill")) next.kind = VV_INK_CONTEXT_FILL;
    else if (vv_is(t, "context-stroke")) next.kind = VV_INK_CONTEXT_STROKE;
    else if (t.n > 4 && !memcmp(t.s, "url(", 4)) {
        const char *close = memchr(t.s, ')', t.n);
        if (!close) return;
        next.kind = VV_INK_LINK;
        next.link = vv_reference(t);
        plain(vv_trim((VvSlice){close + 1, (unsigned)(t.s + t.n - close) - 1}), &next.spare, &next.color);
    } else if (!plain(t, &next.kind, &next.color)) return;
    *out = next;
}

static void font(VvStyle *s, const VvStyle *parent, VvSlice t) {
    static const struct { char name[9]; float size; } names[] = {
        {"xx-small", 9}, {"x-small", 10}, {"small", 13}, {"medium", 16}, {"large", 18},
            {"x-large", 24}, {"xx-large", 32}};
    const VvStyle base = {.font = parent->font, .across = parent->font, .down = parent->font};
    float v;
    if (vv_svg_length(t, &base, VV_OF_WIDTH, &v)) { if (v >= 0) s->font = v; return; }
    for (unsigned i = 0; i < 7; ++i) if (vv_is(t, names[i].name)) s->font = names[i].size;
    if (vv_is(t, "smaller")) s->font = parent->font / 1.2f;
    if (vv_is(t, "larger")) s->font = parent->font * 1.2f;
}

static bool choice(VvSlice t, uint8_t *out, const char *a, const char *b, const char *c) {
    const char *names[] = {a, b, c};
    for (uint8_t i = 0; i < 3; ++i) if (vv_is(t, names[i])) { *out = i; return true; }
    return false;
}

static void inherit(VvStyle *s, const VvStyle *p, VvSvgName name) {
    switch (name) {
        case VV_AT_CLIP_PATH: s->clip = p->clip; break;
        case VV_AT_CLIP_RULE: s->clip_even_odd = p->clip_even_odd; break;
        case VV_AT_COLOR: s->color = p->color; break;
        case VV_AT_DISPLAY: s->hidden = p->hidden; break;
        case VV_AT_FILL: s->fill = p->fill; break;
        case VV_AT_FILL_OPACITY: s->fill_alpha = p->fill_alpha; break;
        case VV_AT_FILL_RULE: s->even_odd = p->even_odd; break;
        case VV_AT_FONT_SIZE: s->font = p->font; break;
        case VV_AT_IMAGE_RENDERING: s->pixelated = p->pixelated; break;
        case VV_AT_MASK: s->mask = p->mask; break;
        case VV_AT_MASK_TYPE: s->alpha_mask = p->alpha_mask; break;
        case VV_AT_OPACITY: s->alpha = p->alpha; break;
        case VV_AT_OVERFLOW: s->overflow = p->overflow; break;
        case VV_AT_STOP_COLOR: s->stop = p->stop; break;
        case VV_AT_STOP_OPACITY: s->stop_alpha = p->stop_alpha; break;
        case VV_AT_STROKE: s->stroke = p->stroke; break;
        case VV_AT_DASHES: s->dashes = p->dashes; break;
        case VV_AT_DASH_OFFSET: s->dash_offset = p->dash_offset; break;
        case VV_AT_CAP: s->cap = p->cap; break;
        case VV_AT_JOIN: s->join = p->join; break;
        case VV_AT_MITER: s->miter = p->miter; break;
        case VV_AT_STROKE_OPACITY: s->stroke_alpha = p->stroke_alpha; break;
        case VV_AT_STROKE_WIDTH: s->width = p->width; break;
        case VV_AT_VISIBILITY: s->invisible = p->invisible; break;
        default: break;
    }
}

static void apply(VvStyle *s, const VvStyle *parent, VvSvgName name, VvSlice t) {
    float v;
    VividColor c;
    if (vv_svg_look(s, parent, name, t) || vv_svg_type(s, parent, name, t)) return;
    if (vv_is(t, "inherit")) { inherit(s, parent, name); return; }
    switch (name) {
        case VV_AT_CLIP_PATH: s->clip = vv_reference(t); break;
        case VV_AT_CLIP_RULE: s->clip_even_odd = vv_is(t, "evenodd"); break;
        case VV_AT_COLOR: if (css(t, &c)) s->color = c; break;
        case VV_AT_DISPLAY: s->hidden = vv_is(t, "none"); break;
        case VV_AT_FILL: ink(&s->fill, t, vv_svg_initial.fill); break;
        case VV_AT_FILL_OPACITY: vv_svg_share(t, &s->fill_alpha); break;
        case VV_AT_FILL_RULE: s->even_odd = vv_is(t, "evenodd"); break;
        case VV_AT_FONT_SIZE: font(s, parent, t); break;
        case VV_AT_IMAGE_RENDERING:
            s->pixelated = vv_is(t, "pixelated") || vv_is(t, "crisp-edges") || vv_is(t, "optimizeSpeed");
            break;
        case VV_AT_MASK: s->mask = vv_reference(t); break;
        case VV_AT_MASK_TYPE: s->alpha_mask = vv_is(t, "alpha"); break;
        case VV_AT_OPACITY: vv_svg_share(t, &s->alpha); break;
        case VV_AT_OVERFLOW: s->overflow = vv_is(t, "visible") || vv_is(t, "auto"); break;
        case VV_AT_STOP_COLOR: if (current(t)) s->stop = s->color; else if (css(t, &c)) s->stop = c; break;
        case VV_AT_STOP_OPACITY: vv_svg_share(t, &s->stop_alpha); break;
        case VV_AT_STROKE: ink(&s->stroke, t, vv_svg_initial.stroke); break;
        case VV_AT_DASHES: s->dashes = vv_is(t, "none") ? (VvSlice){0} : t; break;
        case VV_AT_DASH_OFFSET: vv_svg_length(t, s, VV_OF_BOTH, &s->dash_offset); break;
        case VV_AT_CAP: choice(t, &s->cap, "butt", "round", "square"); break;
        case VV_AT_JOIN:
            if (vv_is(t, "miter-clip"))
                s->join = VV_JOIN_CLIP; else choice(t, &s->join, "miter", "round", "bevel");
        break;
        case VV_AT_MITER: if (vv_svg_length(t, s, VV_OF_ONE, &v) && v >= 1) s->miter = v; break;
        case VV_AT_STROKE_OPACITY: vv_svg_share(t, &s->stroke_alpha); break;
        case VV_AT_STROKE_WIDTH: if (vv_svg_length(t, s, VV_OF_BOTH, &v) && v >= 0) s->width = v; break;
        case VV_AT_VISIBILITY: s->invisible = vv_is(t, "hidden") || vv_is(t, "collapse"); break;
        default: break;
    }
}

static bool early(uint8_t name) {
    return name == VV_AT_FONT_SIZE || name == VV_AT_FONT || name == VV_AT_COLOR;
}

static void each(const VvSvgDoc *doc, VvStyle *s, const VvStyle *parent, unsigned from, unsigned count,
                 bool important, bool first) {
    vv_spend(doc, count * INT64_C(8));
    for (unsigned i = from; i < from + count && *doc->work > 0; ++i) {
        const VvSvgAttribute *a = &doc->attributes[i];
        if (a->name < VV_AT_CLIP_PATH || a->important != important || early(a->name) != first) continue;
        vv_spend(doc, 20 + (int64_t)a->value.n);
        if (a->name == VV_AT_FONT)
            font(s, parent, vv_is(a->value, "inherit") ? a->value : vv_svg_font_size(a->value));
        apply(s, parent, (VvSvgName)a->name, a->value);
    }
}

VvStyle vv_svg_style(const VvSvgDoc *doc, unsigned node, const VvStyle *parent) {
    const VvSvgNode *n = &doc->nodes[node];
    VvStyle s = child(parent);
    vv_spend(doc, 200);
    for (unsigned pass = 0; pass < 2; ++pass) {
        each(doc, &s, parent, n->attributes, n->plain, false, !pass);
        for (unsigned important = 0; important < 2; ++important) {
            for (unsigned i = 0; i < n->rule_count && *doc->work > 0; ++i) {
                const VvSvgRule *r = &doc->rules[doc->matches[n->rules + i]];
                each(doc, &s, parent, r->attributes, r->count, important, !pass);
            }
            each(doc, &s, parent, n->attributes + n->plain, n->count - n->plain, important, !pass);
        }
    }
    if (s.move.n) s.matrix = vv_matrix(parent->matrix, vv_svg_about(doc, s.move, s.origin, &s));
    return s;
}

VvStyle vv_svg_inherited(const VvSvgDoc *doc, unsigned node) {
    unsigned path[VV_SVG_DEPTH], n = 0;
    for (; node && n < VV_SVG_DEPTH; node = doc->nodes[node].parent) path[n++] = node;
    VvStyle s = vv_svg_initial;
    while (n) s = vv_svg_style(doc, path[--n], &s);
    s.matrix = VV_IDENTITY;
    return s;
}
