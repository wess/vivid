#include "letter.h"

enum { VALUES = 1 << 20, LONG = 200000 };

void vv_letter_book_free(struct VvLetterBook *b) {
    if (!b) return;
    for (unsigned i = 0; i < VV_BOOK_SHOTS; ++i) free(b->shots[i].pixels);
    vivid_path_free(b->store);
    free(b);
}

struct VvLetterBook *vv_letter_book(VvSvg *c) {
    struct VvLetterBook *b = *c->book;
    if (!b && (b = *c->book = calloc(1, sizeof(*b)))) b->store = vivid_path();
    return b && b->store ? b : NULL;
}

static const VvKnown *known(VvSvg *c, struct VvLetterBook *b, uint16_t font, uint32_t glyph) {
    if (b->used > VV_BOOK_SLOTS / 2 || b->store->value_count > VALUES || b->store->failed) {
        memset(b->slots, 0, sizeof(b->slots));
        vivid_path_clear(b->store);
        b->used = 0;
    }
    unsigned i = (unsigned)vv_mix((uint64_t)font << 32 | glyph) & (VV_BOOK_SLOTS - 1);
    while (b->slots[i].known && (b->slots[i].glyph != glyph || b->slots[i].font != font))
        i = (i + 1) & (VV_BOOK_SLOTS - 1);
    VvKnown *k = &b->slots[i];
    if (k->known) return k;
    *k = (VvKnown){.glyph = glyph, .font = font, .known = true, .verb = b->store->verb_count,
        .value = b->store->value_count};
    k->picture = !vv_font_outline(c->hub->fonts, font, glyph, b->store);
    k->verbs = b->store->verb_count - k->verb;
    vv_spend(c->doc, 3000 + (int64_t)k->verbs * 20);
    b->used++;
    return k;
}

static void append(VividPath *to, const VividPath *from, const VvKnown *k, VvMatrix m) {
    const float *v = k->verbs ? from->values + k->value : NULL;
#define AT(i) m.a * v[i] + m.c * v[(i) + 1] + m.e, m.b * v[i] + m.d * v[(i) + 1] + m.f
    for (unsigned i = k->verb; i < k->verb + k->verbs; ++i) switch ((VvVerb)from->verbs[i]) {
        case VV_MOVE_TO: vivid_path_move(to, AT(0)); v += 2; break;
        case VV_LINE_TO: vivid_path_line(to, AT(0)); v += 2; break;
        case VV_QUAD_TO: vivid_path_quad(to, AT(0), AT(2)); v += 4; break;
        case VV_CUBIC_TO: vivid_path_cubic(to, AT(0), AT(2), AT(4)); v += 6; break;
        case VV_CLOSE_PATH: vivid_path_close(to); break;
    }
#undef AT
}

static const VvShot *shot(VvSvg *c, struct VvLetterBook *b, uint16_t font, uint32_t glyph) {
    for (unsigned i = 0; i < VV_BOOK_SHOTS; ++i)
        if (b->shots[i].pixels && b->shots[i].font == font && b->shots[i].glyph == glyph) return &b->shots[i];
    VvBitmap m;
    if (!vv_spend(c->doc, 100000) || !vv_font_raster(c->hub->fonts, font, glyph, 0, &m) || !m.color ||
            m.width <= 0 || m.height <= 0) return NULL;
    const size_t bytes = (size_t)m.width * (size_t)m.height * 4;
    uint32_t *pixels = malloc(bytes);
    if (!pixels) return NULL;
    memcpy(pixels, m.pixels, bytes);
    VvShot *s = &b->shots[b->next];
    b->next = (b->next + 1) % VV_BOOK_SHOTS;
    free(s->pixels);
    *s = (VvShot){glyph, font, m.x, m.y, (unsigned)m.width, (unsigned)m.height, pixels};
    return s;
}

static void flush(VvWriting *w, const VvStyle *s, VividPath *path) {
    if (path->verb_count) vv_svg_ink(w->c, s, path, &w->box);
    vivid_path_clear(path);
}

static void letters(VvWriting *w, const VvStrip *strip, struct VvLetterBook *b, VividPath *path) {
    VvSvg *c = w->c;
    const VvStyle *s = &w->looks[strip->look].style;
    for (unsigned i = strip->glyphs; i < strip->glyphs + strip->glyph_count; ++i) {
        const VvPlaced *p = &w->placed[i];
        const VvKnown *k = known(c, b, p->font, p->glyph);
        if (!vv_spend(c->doc, 60 + (int64_t)k->verbs * 15)) break;
        if (!k->picture) {
            append(path, b->store, k, p->m);
            if (path->value_count > LONG) flush(w, s, path);
            continue;
        }
        flush(w, s, path);
        const VvShot *q = shot(c, b, p->font, p->glyph);
        if (!q) continue;
        if (!c->masking) c->colored = true;
        const VvMatrix at = vv_matrix(p->m, (VvMatrix){1, 0, 0, 1, (float)q->x, (float)q->y});
        VvStyle plain = *s;
        plain.alpha = s->alpha * s->fill_alpha;
        plain.pixelated = false;
        vv_svg_pixels(c, &plain, q->pixels, q->width, q->height, at, (VividRect){0, 0,
            (float)q->width, (float)q->height});
    }
    flush(w, s, path);
}

static void bars(VvWriting *w, unsigned from, unsigned to, VividPath *path) {
    for (unsigned i = from; i < to && vv_spend(w->c->doc, 100); ++i) {
        const VvBar *b = &w->bars[i];
        const VvMatrix m = b->m;
        const float x[4] = {b->box.x, b->box.x + b->box.w, b->box.x + b->box.w, b->box.x};
        const float y[4] = {b->box.y, b->box.y, b->box.y + b->box.h, b->box.y + b->box.h};
        for (unsigned k = 0; k < 4; ++k)
            (k ? vivid_path_line : vivid_path_move)(path, m.a * x[k] + m.c * y[k] + m.e,
                m.b * x[k] + m.d * y[k] + m.f);
        vivid_path_close(path);
        if (i + 1 == to || b[1].look != b->look) flush(w, &w->looks[b->look].style, path);
    }
}

static void letter_write(VvWriting *w) {
    struct VvLetterBook *b = vv_letter_book(w->c);
    VividPath *path = b ? vivid_path() : NULL;
    for (unsigned i = 0; path && i < w->strip_count && *w->c->doc->work > 0; ++i) {
        const VvStrip *s = &w->strips[i];
        if (w->looks[s->look].style.invisible) continue;
        bars(w, s->bars, s->bars + s->below, path);
        letters(w, s, b, path);
        bars(w, s->bars + s->below, s->bars + s->bar_count, path);
    }
    vivid_path_free(path);
}

void vv_svg_text(VvSvg *c, unsigned node, const VvStyle *s) {
    VvWriting w = {.c = c};
    if (!c->hub || !vv_spend(c->doc, 1000)) return;
    VvStyle own = *s;
    own.even_odd = own.clip_even_odd = false;
    own.starts = own.middles = own.ends = (VvSlice){0};
    vv_letter_gather(&w, node, &own);
    if (w.letter_count) vv_letter_place(&w);
    if (w.box.w > 0 && c->measure) vv_svg_include(c->measure, vv_map_box(s->matrix, w.box));
    else if (w.box.w > 0) letter_write(&w);
    vv_letter_free(c, w.looks, w.look_capacity, sizeof(*w.looks));
    vv_letter_free(c, w.letters, w.letter_capacity, sizeof(*w.letters));
    vv_letter_free(c, w.text, w.text_capacity, 1);
    vv_letter_free(c, w.placed, w.placed_capacity, sizeof(*w.placed));
    vv_letter_free(c, w.bars, w.bar_capacity, sizeof(*w.bars));
    vv_letter_free(c, w.strips, w.strip_capacity, sizeof(*w.strips));
}
