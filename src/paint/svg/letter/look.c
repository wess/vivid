#include "letter.h"

static unsigned named(VvSlice t, const char *const *names, unsigned count, unsigned otherwise) {
    for (unsigned i = 0; i < count; ++i) if (vv_is(t, names[i])) return i;
    return otherwise;
}
#define NAMED(t, list, otherwise) named(t, list, sizeof(list) / sizeof(*list), otherwise)

static unsigned weight(VvSlice t, unsigned from) {
    float v;
    if (vv_is(t, "normal")) return 400;
    if (vv_is(t, "bold")) return 700;
    if (vv_is(t, "bolder")) return from < 350 ? 400 : from < 550 ? 700 : 900;
    if (vv_is(t, "lighter")) return from < 550 ? 100 : from < 750 ? 400 : 700;
    return vv_svg_numbers(t, &v, 1) == 1 && v >= 1 && v <= 1000 ? (unsigned)v : from;
}

static uint8_t baseline(VvSlice t) {
    static const char *const names[] = {"auto", "text-before-edge", "middle", "central", "text-after-edge",
        "ideographic", "alphabetic", "hanging", "mathematical", "before-edge", "after-edge",
        "text-top", "text-bottom"};
    static const uint8_t is[] = {VV_BASE_AUTO, VV_BASE_TOP, VV_BASE_MIDDLE, VV_BASE_CENTRAL, VV_BASE_BOTTOM,
        VV_BASE_BOTTOM, VV_BASE_AUTO, VV_BASE_HANGING, VV_BASE_MATH, VV_BASE_TOP, VV_BASE_BOTTOM,
        VV_BASE_TOP, VV_BASE_BOTTOM};
    return is[NAMED(t, names, 0)];
}

static uint8_t lines(VvSlice t) {
    static const char *const names[] = {"underline", "overline", "line-through"};
    uint8_t out = 0;
    for (VvSlice word = vv_word(&t); word.n; word = vv_word(&t))
        out |= (uint8_t)(1u << NAMED(word, names, 3) & 7);
    return out;
}

static VvSlice size(VvSlice t, VvSlice *family) {
    while (t.n) {
        VvSlice word = {t.s, 0};
        while (word.n < t.n && word.s[word.n] != ' ') word.n++;
        t = vv_trim((VvSlice){vv_end(word), t.n - word.n});
        const char c = *word.s;
        const bool digit = (c >= '0' && c <= '9') || c == '.';
        const char last = word.s[word.n - 1];
        const bool plain = digit && last >= '0' && last <= '9' && !memchr(word.s, '/', word.n);
        static const char *const names[] = {"xx-small", "x-small", "small", "medium", "large", "x-large",
            "xx-large", "smaller", "larger"};
        if ((!digit || plain) && NAMED(word, names, 9) == 9) continue;
        const char *slash = memchr(word.s, '/', word.n);
        if (slash) word.n = (unsigned)(slash - word.s);
        else if (t.n && *t.s == '/') { t.s++; t.n--; t = vv_trim(t); vv_word(&t); }
        *family = vv_trim(t);
        return word;
    }
    return (VvSlice){0};
}

VvSlice vv_svg_font_size(VvSlice t) { VvSlice family; return size(t, &family); }

static void shorthand(VvType *y, const VvType *up, VvSlice t) {
    VvSlice family = {0};
    const VvSlice height = size(t, &family);
    if (!height.n || !family.n) return;
    y->family = family;
    y->weight = 400;
    y->italic = y->small = y->loose = false;
    VvSlice rest = {t.s, (unsigned)(height.s - t.s)};
    for (VvSlice word = vv_word(&rest); word.n; word = vv_word(&rest)) {
        if (vv_is(word, "italic") || vv_is(word, "oblique")) y->italic = true;
        else if (vv_is(word, "small-caps")) y->small = true;
        else if (vv_is(word, "bolder") || vv_is(word, "lighter"))
            y->weight = (uint16_t)weight(word, up->weight);
        else y->weight = (uint16_t)weight(word, y->weight);
    }
}

static bool inherited(VvType *y, const VvType *p, VvSvgName name) {
    switch (name) {
        case VV_AT_FONT: y->family = p->family;
        y->weight = p->weight;
        y->italic = p->italic;
        y->small = p->small;
        break;
        case VV_AT_FAMILY: y->family = p->family; break;
        case VV_AT_WEIGHT: y->weight = p->weight; break;
        case VV_AT_FONT_STYLE: y->italic = p->italic; break;
        case VV_AT_VARIANT: y->small = p->small; break;
        case VV_AT_FONT_KERNING: case VV_AT_KERNING: y->loose = p->loose; break;
        case VV_AT_LETTER_SPACING: y->letter = p->letter; break;
        case VV_AT_WORD_SPACING: y->word = p->word; break;
        case VV_AT_ANCHOR: y->anchor = p->anchor; break;
        case VV_AT_BASELINE: y->base = p->base; break;
        case VV_AT_ALIGNMENT: y->align = p->align; break;
        case VV_AT_WRITING: y->down = p->down; break;
        case VV_AT_DIRECTION: y->rtl = p->rtl; break;
        case VV_AT_WHITE_SPACE: y->keep = p->keep; break;
        case VV_AT_SHIFT: y->shift = p->shift; break;
        case VV_AT_DECORATION: y->lines = p->lines; break;
        default: return false;
    }
    return true;
}

bool vv_svg_type(VvStyle *s, const VvStyle *parent, VvSvgName name, VvSlice t) {
    static const char *const anchors[] = {"start", "middle", "end"};
    static const char *const falling[] = {"tb", "tb-rl", "vertical-rl", "vertical-lr"};
    static const char *const kept[] = {"pre", "pre-wrap", "pre-line", "break-spaces"};
    VvType *y = &s->type;
    float v;
    if (name < VV_AT_FONT) return false;
    if (vv_is(t, "inherit")) return inherited(y, &parent->type, name);
    switch (name) {
        case VV_AT_FONT: shorthand(y, &parent->type, t); break;
        case VV_AT_FAMILY: y->family = t; break;
        case VV_AT_WEIGHT: y->weight = (uint16_t)weight(t, parent->type.weight); break;
        case VV_AT_FONT_STYLE: y->italic = vv_is(t, "italic") || (t.n >= 7 && !memcmp(t.s, "oblique", 7));
        break;
        case VV_AT_VARIANT: y->small = vv_is(t, "small-caps"); break;
        case VV_AT_FONT_KERNING: y->loose = vv_is(t, "none"); break;
        case VV_AT_KERNING: y->loose = vv_svg_length(t, s, VV_OF_WIDTH, &v) && v == 0; break;
        case VV_AT_LETTER_SPACING: y->letter = vv_svg_length(t, s, VV_OF_WIDTH, &v) ? v : 0; break;
        case VV_AT_WORD_SPACING: y->word = vv_svg_length(t, s, VV_OF_WIDTH, &v) ? v : 0; break;
        case VV_AT_ANCHOR: y->anchor = (uint8_t)NAMED(t, anchors, y->anchor); break;
        case VV_AT_BASELINE: if (!vv_is(t, "no-change")) y->base = baseline(t); break;
        case VV_AT_ALIGNMENT: y->align = vv_is(t, "baseline") ? VV_BASE_AUTO : baseline(t); break;
        case VV_AT_WRITING: y->down = NAMED(t, falling, 4) < 4; break;
        case VV_AT_DIRECTION: y->rtl = vv_is(t, "rtl"); break;
        case VV_AT_WHITE_SPACE: y->keep = NAMED(t, kept, 4) < 4; break;
        case VV_AT_SHIFT: y->shift = t; break;
        case VV_AT_DECORATION: y->lines = lines(t); break;
        default: return false;
    }
    return true;
}
