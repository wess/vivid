#include "letter.h"

static int64_t price(const char *text, size_t bytes) {
    int64_t all = 6000;
    bool plain = true, slow = false;
    for (size_t i = 0; i < bytes; ++i) {
        const uint8_t c = (uint8_t)text[i];
        if (c >= 0xc0) slow = c == 0xe0 || c == 0xe1;
        else if (c < 0x80) slow = false;
        if (c != ' ' && (c < 0x80) != plain) { plain = !plain; all += 1500; }
        all += slow ? 500 : c < 0x80 ? 80 : 150;
    }
    return all;
}

static const VvLook *look_of(const VvWriting *w, unsigned letter) {
    return &w->looks[w->letters[letter].look];
}

static bool shape(VvWriting *w, unsigned from, unsigned to, const char *source, unsigned bytes,
                  VvGlyphs *out, unsigned *mark) {
    VvSvg *c = w->c;
    VvFontRun *runs = NULL;
    char *text = NULL;
    unsigned count = 0, run_capacity = 0, text_capacity = 0;
    const bool rtl = look_of(w, from)->style.type.rtl;
    *mark = rtl != vv_rtl(source, bytes) ? 3 : 0;
    bool ok = vv_spend(c->doc, price(source, bytes)) && vv_letter_room(c, (void **)&text,
        &text_capacity, (size_t)bytes + 4, 1);
    if (ok) {
        memcpy(text, rtl ? "\xe2\x80\x8f" : "\xe2\x80\x8e", *mark);
        memcpy(text + *mark, source, bytes);
        text[*mark + bytes] = 0;
    }
    for (unsigned i = from; i < to && ok; ++i) {
        const unsigned font = look_of(w, i)->font, next = i + 1 < w->letter_count ? w->letters[i + 1].at :
            w->used;
        if (!count || runs[count - 1].font != font) {
            ok = vv_spend(c->doc, 1500) && vv_letter_room(c, (void **)&runs, &run_capacity,
                (size_t)count + 1, sizeof(*runs));
            if (ok) { runs[count] = (VvFontRun){count ? 0 : *mark, font}; count++; }
        }
        if (ok) runs[count - 1].bytes += next - w->letters[i].at;
    }
    ok = ok && vv_font_shape(c->hub->fonts, text, bytes + *mark, runs, count, out);
    if (ok) vv_letter_faces(c, out);
    vv_letter_free(c, runs, run_capacity, sizeof(*runs));
    vv_letter_free(c, text, text_capacity, 1);
    return ok;
}

bool vv_letter_shape(VvWriting *w, unsigned from, unsigned to, VvGlyphs *out, unsigned *mark) {
    const char *source = w->text + w->letters[from].at, *p = source;
    const unsigned bytes = (to < w->letter_count ? w->letters[to].at : w->used) - w->letters[from].at;
    struct VvLetterBook *b = to - from == 1 ? vv_letter_book(w->c) : NULL;
    if (!b) return shape(w, from, to, source, bytes, out, mark);
    const uint32_t code = vv_utf8(&p);
    const unsigned font = look_of(w, from)->font,
        slot = (unsigned)vv_mix((uint64_t)font << 32 | code) % VV_BOOK_LONE;
    const bool known = b->lone[slot].code == code && b->lone[slot].font == font;
    *mark = 0;
    if (known) {
        VvGlyph *g = vv_spend(w->c->doc, 300) ? vv_glyphs_push(out) : NULL;
        if (g) *g = b->lone[slot].glyph;
        return g != NULL;
    }
    if (!shape(w, from, to, source, bytes, out, mark)) return false;
    if (out->count == 1 && !*mark) {
        b->lone[slot].code = code;
        b->lone[slot].font = font;
        b->lone[slot].glyph = out->items[0];
    }
    return true;
}
