#if defined(__linux__)
#include "font.h"

#include <fribidi.h>

static bool letters(VvFonts *f, const char *text, size_t bytes, unsigned *count, bool *rtl) {
    if (!vv_reserve((void **)&f->letters, &f->letter_capacity, bytes + 1, sizeof(Letter), INT32_MAX))
        return false;
    unsigned n = 0;
    for (const char *p = text, *end = text + bytes; p < end;) {
        const uint32_t at = (uint32_t)(p - text), code = vv_utf8(&p);
        f->letters[n++] = (Letter){.code = code, .at = at};
        *rtl |= code >= 0x590 && FRIBIDI_IS_RTL(fribidi_get_bidi_type(code));
    }
    f->letters[n].at = (uint32_t)bytes;
    *count = n;
    return true;
}

static bool levels(VvFonts *f, unsigned count, bool rtl) {
    const size_t each = sizeof(FriBidiChar) + sizeof(FriBidiCharType) +
        sizeof(FriBidiBracketType) + sizeof(FriBidiLevel);
    FriBidiChar *codes = malloc(count * each);
    if (!codes) return false;
    FriBidiCharType *types = (FriBidiCharType *)(codes + count);
    FriBidiBracketType *brackets = (FriBidiBracketType *)(types + count);
    FriBidiLevel *level = (FriBidiLevel *)(brackets + count);
    for (unsigned i = 0; i < count; ++i) codes[i] = f->letters[i].code;
    fribidi_get_bidi_types(codes, (int)count, types);
    fribidi_get_bracket_types(codes, (int)count, types, brackets);
    FriBidiParType base = rtl ? FRIBIDI_PAR_RTL : FRIBIDI_PAR_LTR;
    const bool ok = fribidi_get_par_embedding_levels_ex(types, brackets, (int)count, &base, level) != 0;
    for (unsigned i = 0; ok && i < count; ++i) f->letters[i].level = level[i];
    free(codes);
    return ok;
}

static void scripts(VvFonts *f, unsigned count) {
    hb_unicode_funcs_t *unicode = hb_unicode_funcs_get_default();
    hb_script_t last = HB_SCRIPT_COMMON;
    unsigned waiting = 0;
    for (unsigned i = 0; i < count; ++i) {
        const hb_script_t s = hb_unicode_script(unicode, f->letters[i].code);
        const bool real = s != HB_SCRIPT_COMMON && s != HB_SCRIPT_INHERITED && s != HB_SCRIPT_UNKNOWN;
        if (real && last == HB_SCRIPT_COMMON) for (; waiting < i; ++waiting) f->letters[waiting].script = s;
        if (real) last = s;
        f->letters[i].script = last;
    }
}

static void fonts(VvFonts *f, const char *text, size_t bytes, unsigned count,
                  const VvFontRun *runs, unsigned run_count) {
    size_t end = runs[0].bytes;
    for (unsigned i = 0, run = 0; i < count;) {
        while (f->letters[i].at >= end && run + 1 < run_count) end += runs[++run].bytes;
        const unsigned wanted = runs[run].font < f->face_count ? runs[run].font : 0;
        const size_t next = vv_grapheme_next(text, bytes, f->letters[i].at);
        uint32_t codes[16];
        unsigned n = 0, to = i;
        for (; to < count && (to == i || f->letters[to].at < next); ++to)
            if (n < 16) codes[n++] = f->letters[to].code;
        const unsigned face = font_cover(f, wanted, codes, n);
        for (; i < to; ++i) f->letters[i].font = (uint16_t)face;
    }
}

static unsigned split(VvFonts *f, unsigned count) {
    unsigned n = 0;
    for (unsigned i = 0; i < count; ++i) {
        const Letter *a = &f->letters[i], *b = i ? a - 1 : NULL;
        if (b && a->font == b->font && a->level == b->level && a->script == b->script) {
            f->spans[n - 1].end = i + 1;
            continue;
        }
        if (!vv_reserve((void **)&f->spans, &f->span_capacity, (size_t)n + 1, sizeof(Span), INT32_MAX))
            return 0;
        f->spans[n++] = (Span){i, i + 1};
    }
    return n;
}

static void reorder(VvFonts *f, unsigned count) {
    int8_t high = 0;
    for (unsigned i = 0; i < count; ++i)
        if (f->letters[f->spans[i].start].level > high) high = f->letters[f->spans[i].start].level;
    for (; high > 0; --high)
        for (unsigned i = 0; i < count; ++i) {
            unsigned end = i;
            while (end < count && f->letters[f->spans[end].start].level >= high) end++;
            for (unsigned a = i, b = end; a + 1 < b; ++a) {
                const Span swap = f->spans[a];
                f->spans[a] = f->spans[--b];
                f->spans[b] = swap;
            }
            i = end;
        }
}

static bool emit(VvFonts *f, const char *text, size_t bytes, Span span, VvGlyphs *out) {
    const Letter *first = &f->letters[span.start];
    const uint32_t from = first->at, to = f->letters[span.end].at;
    const bool rtl = first->level & 1;
    hb_buffer_t *b = f->buffer;
    hb_buffer_clear_contents(b);
    hb_buffer_add_utf8(b, text, (int)bytes, from, (int)(to - from));
    hb_buffer_set_direction(b, rtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
    hb_buffer_set_script(b, first->script);
    hb_buffer_set_language(b, hb_language_get_default());
    const Face *face = &f->faces[first->font];
    hb_shape(face->font, b, face->features, face->feature_count);
    unsigned count = 0;
    const hb_glyph_info_t *info = hb_buffer_get_glyph_infos(b, &count);
    const hb_glyph_position_t *at = hb_buffer_get_glyph_positions(b, &count);
    if (!hb_buffer_allocation_successful(b)) return false;
    for (unsigned i = 0; i < count; ++i) {
        VvGlyph *g = vv_glyphs_push(out);
        if (!g) return false;
        *g = (VvGlyph){.glyph = info[i].codepoint, .cluster = info[i].cluster, .font = first->font,
            .rtl = rtl, .x = (float)at[i].x_offset / 64, .y = (float)at[i].y_offset / 64,
            .advance = (float)at[i].x_advance / 64};
        const unsigned char c = (unsigned char)text[info[i].cluster];
        if (c < 32 || c == 127) {
            hb_codepoint_t space = 0;
            hb_font_get_nominal_glyph(f->faces[first->font].font, ' ', &space);
            g->glyph = space;
            g->advance = 0;
        }
    }
    out->mixed |= rtl;
    return true;
}

bool vv_font_shape(VvFonts *f, const char *text, size_t bytes, const VvFontRun *runs,
                   unsigned count, VvGlyphs *out) {
    if (!bytes || !count) return true;
    if (!f->face_count || bytes > INT32_MAX / 2) return false;
    unsigned n = 0;
    bool rtl = false;
    if (!letters(f, text, bytes, &n, &rtl)) return false;
    const bool from_right = rtl && vv_rtl(text, bytes);
    if (rtl && !levels(f, n, from_right)) return false;
    scripts(f, n);
    fonts(f, text, bytes, n, runs, count);
    const unsigned spans = split(f, n);
    if (!spans) return false;
    if (rtl) reorder(f, spans);
    for (unsigned i = 0; i < spans; ++i) if (!emit(f, text, bytes, f->spans[i], out)) return false;
    out->rtl = out->mixed && from_right;
    return true;
}
#else
typedef int vivid_shape_linux_unused;
#endif
