#include "letter.h"

bool vv_letter_room(VvSvg *c, void **items, unsigned *capacity, size_t count, size_t size) {
    size_t *const left = c->doc->memory;
    if (count <= *capacity) return true;
    if ((count + 16) * size * 2 > *left) return false;
    const unsigned before = *capacity;
    if (!vv_reserve(items, capacity, count, size, UINT32_MAX / 8)) return false;
    *left -= (size_t)(*capacity - before) * size;
    return true;
}

void vv_letter_free(VvSvg *c, void *items, unsigned capacity, size_t size) {
    *c->doc->memory += (size_t)capacity * size;
    free(items);
}

static bool put(VvWriting *w, uint32_t code, unsigned look, unsigned route) {
    if (!vv_letter_room(w->c, (void **)&w->letters, &w->letter_capacity,
            (size_t)w->letter_count + 1, sizeof(*w->letters))) return false;
    w->letters[w->letter_count++] = (VvLetter){.x = NAN, .y = NAN, .dx = NAN, .dy = NAN, .turn = NAN,
        .at = w->used, .look = look, .route = route};
    w->used += (unsigned)vv_encode(code, w->text + w->used);
    return true;
}

static void characters(VvWriting *w, VvSlice t, unsigned look, unsigned route) {
    const VvStyle *s = &w->looks[look].style;
    if (!t.n || !(s->font > 0) || !vv_spend(w->c->doc, 30 + (int64_t)t.n * 12)) return;
    if (!vv_letter_room(w->c, (void **)&w->text, &w->text_capacity, w->used + (size_t)t.n * 4 + 8, 1)) return;
    /* Invalid bytes grow threefold, so the source waits where they can't reach it. */
    char *const from = w->text + w->used + (size_t)t.n * 3, *const end = from + t.n;
    memcpy(from, t.s, t.n);
    memset(end, 0, 8);
    for (const char *p = from; p < end;) {
        uint32_t code = vv_utf8(&p);
        if (code == '\r' && *p == '\n') continue;
        if (code == '\t' || code == '\n' || code == '\r') code = ' ';
        if (code < 32 || code == 127) continue;
        const bool space = code == ' ' && !s->type.keep;
        if (space && w->blank) continue;
        if (!put(w, code, look, route)) return;
        w->blank = space;
    }
}

static void spread(VvWriting *w, unsigned node, unsigned look, VvSvgName name, unsigned from) {
    VvSlice t = vv_svg_get(w->c->doc, node, name);
    const VvStyle *s = &w->looks[look].style;
    const bool across = name == VV_AT_X || name == VV_AT_DX;
    float v = 0;
    for (unsigned i = from; i < w->letter_count && vv_spend(w->c->doc, 15); ++i) {
        const VvSlice word = vv_word(&t);
        if (word.n ? !(name == VV_AT_ROTATE ? vv_svg_numbers(word, &v, 1) == 1 : vv_svg_length(word, s,
                across ? VV_OF_WIDTH : VV_OF_HEIGHT, &v)) : name != VV_AT_ROTATE || i == from) return;
        VvLetter *l = &w->letters[i];
        float *const to = name == VV_AT_X ? &l->x : name == VV_AT_Y ? &l->y : name == VV_AT_DX ? &l->dx :
            name == VV_AT_DY ? &l->dy : &l->turn;
        if (isnan(*to)) *to = v;
    }
}

static void shift(VvLook *l) {
    const VvSlice t = l->style.type.shift;
    const VvStyle own = {.font = l->style.font, .across = l->style.font, .down = l->style.font};
    float v;
    if (vv_is(t, "sub")) l->subs++;
    else if (vv_is(t, "super")) l->supers++;
    else if (t.n && vv_svg_length(t, &own, VV_OF_HEIGHT, &v)) l->raise += v;
}

static bool look(VvWriting *w, unsigned node, const VvStyle *s, unsigned up, unsigned *out) {
    if (!vv_letter_room(w->c, (void **)&w->looks, &w->look_capacity,
            (size_t)w->look_count + 1, sizeof(*w->looks))) return false;
    const unsigned at = *out = w->look_count++;
    VvLook *l = &w->looks[at];
    *l = (VvLook){0};
    if (up != at) *l = w->looks[up];
    l->style = *s;
    const VvSlice space = vv_svg_get(w->c->doc, node, VV_AT_SPACE),
        length = vv_svg_get(w->c->doc, node, VV_AT_TEXT_LENGTH);
    if (space.n) l->style.type.keep = vv_is(space, "preserve");
    const unsigned lines = up == at ? s->type.drawn | s->type.lines : s->type.lines;
    if (lines & VV_LINE_UNDER) l->under = at + 1;
    if (lines & VV_LINE_OVER) l->over = at + 1;
    if (lines & VV_LINE_THROUGH) l->through = at + 1;
    if (up != at) shift(l);
    float v;
    if (length.n && vv_svg_length(length, s, VV_OF_WIDTH, &v) && v >= 0) {
        l->fitted = at + 1;
        l->length = v;
        l->squeeze = vv_is(vv_svg_get(w->c->doc, node, VV_AT_LENGTH_ADJUST), "spacingAndGlyphs");
    }
    vv_letter_font(w->c, l);
    return true;
}

static void walk(VvWriting *w, unsigned node, unsigned at, unsigned route, unsigned depth) {
    const VvSvgDoc *doc = w->c->doc;
    const unsigned from = w->letter_count;
    for (unsigned i = doc->nodes[node].first; i && depth < VV_SVG_DEPTH && vv_spend(doc, 40);
            i = doc->nodes[i].next) {
        const VvSvgTag tag = (VvSvgTag)doc->nodes[i].tag;
        if (tag == VV_SVG_LETTERS) { characters(w, vv_svg_get(doc, i, VV_AT_LETTERS), at, route); continue; }
        const bool along = tag == VV_SVG_TEXT_PATH;
        if ((tag != VV_SVG_TSPAN && tag != VV_SVG_A && tag != VV_SVG_TREF && !along) ||
            (along && doc->nodes[node].tag != VV_SVG_TEXT) || !vv_svg_fits(doc, i)) continue;
        VvStyle s = vv_svg_style(doc, i, &w->looks[at].style);
        s.matrix = w->looks[at].style.matrix;
        s.alpha = 1;
        unsigned own;
        if (s.hidden || !look(w, i, &s, at, &own)) continue;
        const unsigned first = w->letter_count;
        if (tag == VV_SVG_TREF) {
            const unsigned target = vv_svg_find(doc, vv_reference(vv_svg_get(doc, i, VV_AT_HREF)));
            unsigned n = target;
            while (n && vv_spend(doc, 20)) {
                if (doc->nodes[n].tag == VV_SVG_LETTERS)
                    characters(w, vv_svg_get(doc, n, VV_AT_LETTERS), own, route);
                if (doc->nodes[n].first) { n = doc->nodes[n].first; continue; }
                while (n != target && !doc->nodes[n].next) n = doc->nodes[n].parent;
                n = n == target ? 0 : doc->nodes[n].next;
            }
            for (unsigned k = 0; k < 5; ++k)
                spread(w, i, own, (VvSvgName[]){VV_AT_X, VV_AT_Y, VV_AT_DX, VV_AT_DY, VV_AT_ROTATE}[k],
                    first);
        } else walk(w, i, own, along ? i : route, depth + 1);
        if (along && first < w->letter_count) w->letters[first].fresh = true;
    }
    static const VvSvgName lists[] = {VV_AT_X, VV_AT_Y, VV_AT_DX, VV_AT_DY, VV_AT_ROTATE};
    const bool along = doc->nodes[node].tag == VV_SVG_TEXT_PATH;
    for (unsigned k = along ? 4 : 0; k < 5; ++k) spread(w, node, at, lists[k], from);
}

void vv_letter_gather(VvWriting *w, unsigned node, const VvStyle *s) {
    unsigned at;
    VvStyle own = *s;
    own.alpha = 1;
    w->blank = true;
    w->down = s->type.down;
    for (unsigned up = w->c->doc->nodes[node].parent; up; up = w->c->doc->nodes[up].parent) {
        const VvSlice space = vv_svg_get(w->c->doc, up, VV_AT_SPACE);
        if (!space.n) continue;
        own.type.keep |= vv_is(space, "preserve");
        break;
    }
    if (!look(w, node, &own, 0, &at)) return;
    walk(w, node, at, 0, 0);
    if (w->blank && w->letter_count) w->used = w->letters[--w->letter_count].at;
}
