#include "chunk.h"

static void bar(Chunk *k, unsigned from, unsigned to, float down, unsigned look) {
    VvWriting *w = k->w;
    const VvLook *l = look_of(w, from);
    const Cluster *before = NULL;
    for (unsigned i = from; i < to; ++i) {
        const unsigned at = k->at[i - k->from];
        const Cluster *q = at ? &k->clusters[at - 1] : NULL;
        if (!q || q->gone || !vv_spend(w->c->doc, 20)) continue;
        VvBar *b = before ? &w->bars[w->bar_count - 1] : NULL;
        const VividRect own = q->free ? (VividRect){0, down - l->thickness / 2, q->advance,
            l->thickness} : (VividRect){q->x, q->y + down - l->thickness / 2, q->advance, l->thickness};
        const bool same = b && !before->free && !q->free && before->y == q->y;
        if (same && fabsf(b->box.x + b->box.w - own.x) < 0.01f) b->box.w += own.w;
        else if (same && fabsf(own.x + own.w - b->box.x) < 0.01f) { b->box.x = own.x; b->box.w += own.w; }
        else if (vv_letter_room(w->c, (void **)&w->bars, &w->bar_capacity,
            (size_t)w->bar_count + 1, sizeof(*b)))
            w->bars[w->bar_count++] = (VvBar){q->free ? vv_matrix(k->m, q->m) : k->m, own, look};
        else return;
        before = q;
    }
}

static void glyphs(Chunk *k, const Cluster *q) {
    VvWriting *w = k->w;
    const VvLook *l = look_of(w, q->letter);
    const float by = l->style.font / VV_LETTER_EM;
    const VvMatrix m = vv_matrix(vv_matrix(k->m, q->m), (VvMatrix){by * q->narrow, 0, 0, by, 0, 0});
    float pen = 0;
    if (!vv_letter_room(w->c, (void **)&w->placed, &w->placed_capacity,
            (size_t)w->placed_count + q->count, sizeof(*w->placed))) return;
    for (unsigned i = q->first; i < q->first + q->count; ++i) {
        const VvGlyph *g = &k->glyphs.items[i];
        w->placed[w->placed_count++] = (VvPlaced){g->glyph, g->font, w->letters[q->letter].look,
            vv_matrix(m, move(pen + g->x, -g->y))};
        pen += g->advance;
    }
    if (!(q->width > 0)) return;
    const VividRect box = {0, -l->ascent, q->advance > 0 ? q->advance : 1, l->ascent + l->descent};
    vv_svg_include(&w->box, vv_map_box(vv_matrix(k->m, q->m), box));
}

void vv_letter_strips(Chunk *k) {
    VvWriting *w = k->w;
    for (unsigned from = k->from, to; from < k->to && vv_spend(w->c->doc, 60); from = to) {
        const unsigned at = w->letters[from].look;
        const VvLook *l = &w->looks[at];
        for (to = from + 1; to < k->to && w->letters[to].look == at; ++to) {}
        if (!vv_letter_room(w->c, (void **)&w->strips, &w->strip_capacity,
                (size_t)w->strip_count + 1, sizeof(*w->strips))) return;
        VvStrip *s = &w->strips[w->strip_count++];
        const float half = (l->ascent + l->descent) / 2;
        *s = (VvStrip){.look = at, .glyphs = w->placed_count, .bars = w->bar_count};
        if (l->over) bar(k, from, to, w->down ? -half : -l->ascent, l->over - 1);
        if (l->under) bar(k, from, to, w->down ? half : l->underline, l->under - 1);
        s->below = w->bar_count - s->bars;
        if (l->through) bar(k, from, to, w->down ? 0 : -l->strike, l->through - 1);
        s->bar_count = w->bar_count - s->bars;
        for (unsigned i = from; i < to && vv_spend(w->c->doc, 60); ++i) {
            const unsigned cluster = k->at[i - k->from];
            if (cluster && !k->clusters[cluster - 1].gone) glyphs(k, &k->clusters[cluster - 1]);
        }
        s->glyph_count = w->placed_count - s->glyphs;
    }
}
