#include "../internal.h"

static bool blank(char c) { return c == ' ' || c == ',' || c == '\t' || c == '\n' || c == '\r'; }

unsigned vv_font_features(const char *s, VvFeature out[VV_FEATURES]) {
    unsigned n = 0;
    while (s && *s && n < VV_FEATURES) {
        while (blank(*s)) s++;
        const bool off = *s == '-';
        if (off || *s == '+') s++;
        const char *const from = s;
        while (*s && !blank(*s)) s++;
        const size_t size = (size_t)(s - from);
        if (size < 4 || (size > 4 && (from[4] != '=' || size < 6 || size > 9))) continue;
        VvFeature f = {.value = off ? 0 : 1};
        bool fits = true;
        for (unsigned i = 0; i < 4; ++i) {
            fits &= from[i] > ' ' && from[i] < 127;
            f.tag = f.tag << 8 | (unsigned char)from[i];
        }
        if (size > 4) f.value = 0;
        for (size_t i = 5; i < size; ++i) {
            fits &= from[i] >= '0' && from[i] <= '9';
            f.value = f.value * 10 + (uint32_t)(from[i] - '0');
        }
        if (fits) out[n++] = f;
    }
    return n;
}

unsigned vv_font_families(const char *s, VvFamily out[VV_FAMILIES]) {
    unsigned n = 0;
    while (s && *s && n < VV_FAMILIES) {
        const char *from = s, *to = s += strcspn(s, ",");
        if (*s) s++;
        while (from < to && (blank(*from) || *from == '"' || *from == '\'')) from++;
        while (to > from && (blank(to[-1]) || to[-1] == '"' || to[-1] == '\'')) to--;
        const size_t size = (size_t)(to - from);
        if (!size || size >= sizeof(out->name)) continue;
        memcpy(out[n].name, from, size);
        out[n++].name[size] = 0;
    }
    return n;
}

bool vv_font_system(const char *name) {
    return !name || !*name || !strcmp(name, VV_SANS) || !strcmp(name, "system-ui");
}

/* Odd, because fonts that the system chose have even keys. */
uint64_t vv_font_key(const VvWish *w) {
    const struct { float px; unsigned weight, italic; } look = {vv_font_pixels(w), w->weight, w->italic};
    const char *const family = vv_font_system(w->family) ? VV_SANS : w->family,
        *const features = w->features ? w->features : "";
    return vv_hash(vv_hash(vv_hash(11, &look, sizeof(look)), family, strlen(family) + 1),
        features, strlen(features)) | 1;
}

float vv_font_pixels(const VvWish *w) { return roundf(w->pixels * 2) / 2; }
