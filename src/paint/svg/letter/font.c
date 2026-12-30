#include "letter.h"

enum { LOOKUP = 300000, OPEN = 500000 };

static void add(struct VvDrawnFonts *d, const VvSvgDoc *doc, unsigned font) {
    const uint8_t bit = (uint8_t)(1u << (font & 7));
    if (font > UINT16_MAX || d->faces[font >> 3] & bit) return;
    d->faces[font >> 3] |= bit;
    d->count++;
    vv_spend(doc, OPEN);
}

void vv_letter_faces(VvSvg *c, const VvGlyphs *glyphs) {
    vv_spend(c->doc, glyphs->count);
    for (unsigned i = 0; i < glyphs->count; ++i)
        if (!i || glyphs->items[i].font != glyphs->items[i - 1].font)
            add(c->hub->drawn_fonts, c->doc, glyphs->items[i].font);
}

void vv_letter_forget(VvHub *hub) {
    if (hub->drawn_fonts) memset(hub->drawn_fonts->recent, 0, sizeof(hub->drawn_fonts->recent));
}

static void features(const VvType *y, char out[40]) {
    snprintf(out, 40, "%s%s%s", y->small ? "smcp " : "", y->loose ? "-kern " : "",
        y->letter != 0 ? "-liga -clig" : "");
}

static bool family(VvSvg *c, VvSlice list, VvFamily *out) {
    char text[512];
    VvFamily names[VV_FAMILIES];
    if (!list.n || list.n >= sizeof(text)) return false;
    memcpy(text, list.s, list.n);
    text[list.n] = 0;
    const unsigned count = vv_font_families(text, names);
    for (unsigned i = 0; i < count && vv_spend(c->doc, LOOKUP); ++i) {
        if (!vv_font_system(names[i].name) && !vv_font_known(c->hub->fonts, names[i].name)) continue;
        *out = names[i];
        return true;
    }
    return false;
}

static unsigned find(VvSvg *c, const VvStyle *s) {
    const VvType *y = &s->type;
    VvHub *hub = c->hub;
    if (!hub->drawn_fonts && !(hub->drawn_fonts = calloc(1, sizeof(*hub->drawn_fonts)))) return 0;
    struct VvDrawnFonts *d = hub->drawn_fonts;
    char wanted[40];
    features(y, wanted);
    const unsigned weight = (y->weight + 50u) / 100 * 100, look[2] = {weight ? weight : 100, y->italic};
    const uint64_t key = vv_hash(vv_hash(vv_hash(31, look, sizeof(look)), wanted, strlen(wanted)),
        y->family.n ? y->family.s : "", y->family.n) | 1;
    vv_spend(c->doc, 100 + (int64_t)y->family.n);
    for (unsigned i = 0; i < VV_DRAWN_RECENT; ++i) if (d->recent[i].key == key) return d->recent[i].font;
    VvFamily name = {VV_SERIF};
    family(c, y->family, &name);
    const bool full = d->count >= VV_DRAWN_FACES;
    const unsigned font = vv_font_open(hub->fonts, &(VvWish){full ? VV_SERIF : name.name,
        full ? NULL : wanted, full ? 400 : look[0], !full && y->italic, VV_LETTER_EM});
    add(d, c->doc, font);
    d->recent[d->next].key = key;
    d->recent[d->next].font = font;
    d->next = (d->next + 1) % VV_DRAWN_RECENT;
    return font;
}

void vv_letter_font(VvSvg *c, VvLook *l) {
    VvFontMetrics m;
    VvFontDetail d;
    l->font = find(c, &l->style);
    vv_spend(c->doc, 1000);
    vv_font_metrics(c->hub->fonts, l->font, &m);
    vv_font_detail(c->hub->fonts, l->font, &d);
    const float k = l->style.font / VV_LETTER_EM;
    l->ascent = m.ascent * k;
    l->descent = m.descent * k;
    l->xheight = m.xheight * k;
    l->underline = m.underline * k;
    l->thickness = m.thickness * k;
    l->strike = d.strike * k;
    l->below = d.below * k;
    l->above = d.above * k;
}
