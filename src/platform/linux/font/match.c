#if defined(__linux__)
#include "font.h"

enum { STYLES = 4096 };

static const char *generic(const char *family) { return vv_font_system(family) ? VV_SANS : family; }

static FcPattern *query(VvFonts *f, const VvFamily *names, unsigned count, unsigned weight, bool italic) {
    FcPattern *q = FcPatternCreate();
    if (!q) return NULL;
    for (unsigned i = 0; i < count; ++i)
        FcPatternAddString(q, FC_FAMILY, (const FcChar8 *)generic(names[i].name));
    if (!count) FcPatternAddString(q, FC_FAMILY, (const FcChar8 *)VV_SANS);
    FcPatternAddDouble(q, FC_WEIGHT,
        FcWeightFromOpenTypeDouble(weight ? vv_clamp((float)weight, 1, 1000) : 400));
    FcPatternAddInteger(q, FC_SLANT, italic ? FC_SLANT_ITALIC : FC_SLANT_ROMAN);
    FcPatternAddBool(q, FC_SCALABLE, FcTrue);
    FcConfigSubstitute(f->config, q, FcMatchPattern);
    FcDefaultSubstitute(q);
    return q;
}

unsigned font_style(VvFonts *f, const VvWish *w) {
    const char *const family = generic(w->family);
    const unsigned look[2] = {w->weight, w->italic};
    const uint64_t key = vv_hash(vv_hash(17, look, sizeof(look)), family, strlen(family));
    for (unsigned i = 0; i < f->style_count; ++i) if (f->styles[i].key == key) return i;
    if (!vv_reserve((void **)&f->styles, &f->style_capacity, (size_t)f->style_count + 1,
        sizeof(Style), STYLES))
        return 0;
    VvFamily names[VV_FAMILIES];
    Style s = {.key = key, .name_count = vv_font_families(family, names),
        .weight = w->weight, .italic = w->italic};
    s.query = query(f, names, s.name_count, w->weight, w->italic);
    s.names = s.name_count ? malloc(s.name_count * sizeof(*names)) : NULL;
    if (s.names) memcpy(s.names, names, s.name_count * sizeof(*names)); else s.name_count = 0;
    f->styles[f->style_count] = s;
    return f->style_count++;
}

static FcPattern *registered(const VvFonts *f, const char *family, unsigned weight, bool italic) {
    FcPattern *best = NULL;
    double distance = 0;
    for (unsigned i = 0; i < f->added_count; ++i) {
        FcPattern *p = f->added[i].pattern;
        FcChar8 *name;
        bool same = false;
        for (int n = 0; !same && FcPatternGetString(p, FC_FAMILY, n, &name) == FcResultMatch; ++n)
            same = !FcStrCmpIgnoreCase(name, (const FcChar8 *)family);
        if (!same) continue;
        double heavy = FC_WEIGHT_REGULAR;
        int slant = FC_SLANT_ROMAN;
        FcPatternGetDouble(p, FC_WEIGHT, 0, &heavy);
        FcPatternGetInteger(p, FC_SLANT, 0, &slant);
        const double off = fabs(FcWeightToOpenTypeDouble(heavy) - (weight ? weight : 400)) +
            ((slant > 0) != italic ? 2000 : 0);
        if (!best || off < distance) { best = p; distance = off; }
    }
    return best;
}

static bool installed(VvFonts *f, const char *family) {
    static const char *const generics[] = {VV_SANS, VV_SERIF, VV_MONO, "cursive", "fantasy", "emoji"};
    for (unsigned i = 0; i < 6; ++i) if (!strcmp(family, generics[i])) return true;
    VvFamily name = {0};
    memcpy(name.name, family, strlen(family) < sizeof(name.name) ? strlen(family) : 0);
    FcPattern *q = query(f, &name, 1, 400, false);
    FcResult result;
    FcPattern *found = q ? FcFontMatch(f->config, q, &result) : NULL;
    FcChar8 *is;
    bool same = false;
    for (int n = 0; found && !same && FcPatternGetString(found, FC_FAMILY, n, &is) == FcResultMatch; ++n)
        same = !FcStrCmpIgnoreCase(is, (const FcChar8 *)family);
    if (found) FcPatternDestroy(found);
    if (q) FcPatternDestroy(q);
    return same;
}

bool vv_font_known(VvFonts *f, const char *family) {
    return registered(f, family, 400, false) || installed(f, family);
}

static void axes_for(const Style *s, char axes[32]) {
    snprintf(axes, 32, "wght=%u", s->weight ? s->weight : 400);
}

FcPattern *font_match(VvFonts *f, unsigned style, char axes[32]) {
    *axes = 0;
    if (style >= f->style_count) return NULL;
    const Style *s = &f->styles[style];
    for (unsigned i = 0; i < s->name_count && f->added_count; ++i) {
        FcPattern *own = registered(f, generic(s->names[i].name), s->weight, s->italic);
        if (own) { axes_for(s, axes); return own; }
        if (i + 1 < s->name_count && installed(f, generic(s->names[i].name))) break;
    }
    FcResult result;
    return s->query ? FcFontMatch(f->config, s->query, &result) : NULL;
}

static bool covers(const VvFonts *f, unsigned face, const uint32_t *codes, unsigned count) {
    for (unsigned i = 0; i < count; ++i)
        if (!font_ignored(codes[i]) && !font_has(f, face, codes[i])) return false;
    return true;
}

static bool listed(const FcPattern *p, const uint32_t *codes, unsigned count) {
    FcCharSet *set;
    if (FcPatternGetCharSet(p, FC_CHARSET, 0, &set) != FcResultMatch) return false;
    for (unsigned i = 0; i < count; ++i)
        if (!font_ignored(codes[i]) && !FcCharSetHasChar(set, codes[i])) return false;
    return true;
}

static bool colored(const FcPattern *p) {
    FcBool color = FcFalse;
    return FcPatternGetBool(p, FC_COLOR, 0, &color) == FcResultMatch && color;
}

static const FcPattern *emoji(VvFonts *f) {
    if (f->emoji_known) return f->emoji;
    f->emoji_known = true;
    FcPattern *q = FcPatternCreate();
    if (!q) return NULL;
    FcPatternAddString(q, FC_FAMILY, (const FcChar8 *)"emoji");
    FcPatternAddBool(q, FC_COLOR, FcTrue);
    FcConfigSubstitute(f->config, q, FcMatchPattern);
    FcDefaultSubstitute(q);
    FcResult result;
    FcPattern *found = FcFontMatch(f->config, q, &result);
    FcPatternDestroy(q);
    if (found && !colored(found)) { FcPatternDestroy(found); found = NULL; }
    return f->emoji = found;
}

static unsigned open(VvFonts *f, unsigned like, FcPattern *found) {
    FcPattern *ready = FcFontRenderPrepare(f->config, f->styles[f->faces[like].style].query, found);
    const unsigned face = ready ? font_face(f, 0, ready, NULL, f->faces[like].style, f->faces[like].px) :
        FONT_NONE;
    if (ready) FcPatternDestroy(ready);
    return face;
}

unsigned font_cover(VvFonts *f, unsigned face, const uint32_t *codes, unsigned count) {
    bool picture = font_emoji(codes[0]);
    for (unsigned i = 1; i < count; ++i) {
        if (codes[i] == 0xfe0f) picture = true;
        if (codes[i] == 0xfe0e) picture = false;
    }
    if (picture && emoji(f) && listed(f->emoji, codes, 1)) {
        const unsigned color = font_face(f, 0, f->emoji, NULL, f->faces[face].style, f->faces[face].px);
        if (color != FONT_NONE) return color;
    }
    if (covers(f, face, codes, count)) return face;
    Style *s = &f->styles[f->faces[face].style];
    for (unsigned i = 0; i < s->name_count && f->added_count; ++i) {
        FcPattern *own = registered(f, s->names[i].name, s->weight, s->italic);
        if (!own || !listed(own, codes, count)) continue;
        char axes[32];
        axes_for(s, axes);
        const unsigned other = font_face(f, 0, own, axes, f->faces[face].style, f->faces[face].px);
        if (other != FONT_NONE) return other;
    }
    FcResult result;
    if (!s->others && s->query) s->others = FcFontSort(f->config, s->query, FcTrue, NULL, &result);
    for (unsigned pass = 0; s->others && pass < 4; ++pass)
        for (int i = 0; i < s->others->nfont; ++i) {
            FcPattern *p = s->others->fonts[i];
            if (colored(p) != (pass > 1) || !listed(p, codes, pass & 1 ? 1 : count)) continue;
            const unsigned other = open(f, face, p);
            if (other != FONT_NONE) return other;
        }
    return face;
}

void font_match_free(VvFonts *f) {
    for (unsigned i = 0; i < f->style_count; ++i) {
        if (f->styles[i].query) FcPatternDestroy(f->styles[i].query);
        if (f->styles[i].others) FcFontSetDestroy(f->styles[i].others);
        free(f->styles[i].names);
    }
    if (f->emoji) FcPatternDestroy(f->emoji);
    free(f->styles);
}
#else
typedef int vivid_match_linux_unused;
#endif
