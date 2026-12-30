#include "../internal.h"

/* Walking a long line for each caret takes too long, so a long shape remembers where its parts are. */
enum { SHORT = 64 };

static void straight(const VvShape *s, double *pens) {
    double x = 0;
    for (unsigned g = 0; g < s->count; ++g) { pens[g] = x; x += (double)s->glyphs[g].advance; }
    pens[s->count] = x;
}

static void mixed(const VvShape *s, double *pens) {
    for (size_t i = 0; i <= s->bytes; ++i) pens[i] = NAN;
    double x = 0;
    for (unsigned g = 0; g < s->count;) {
        const uint32_t cluster = s->glyphs[g].cluster;
        const bool rtl = s->glyphs[g].rtl;
        const double left = x;
        for (; g < s->count && s->glyphs[g].cluster == cluster; ++g) x += (double)s->glyphs[g].advance;
        if (isnan(pens[cluster])) pens[cluster] = rtl ? x : left;
    }
    const double end = s->rtl ? 0 : x;
    double last = end;
    for (size_t i = 0; i < s->bytes; ++i) if (isnan(pens[i])) pens[i] = last; else last = pens[i];
    pens[s->bytes] = end;
}

const double *vv_pens(const Vivid *ui, const VvShape *shape) {
    VvShape *s = (VvShape *)(uintptr_t)shape;
    if (s->pens || s->count < SHORT) return s->pens;
    const size_t count = (s->mixed ? s->bytes : s->count) + (size_t)1;
    double *pens = malloc(count * sizeof(*pens));
    if (!pens) return NULL;
    if (s->mixed) mixed(s, pens);
    else straight(s, pens);
    s->pens = pens;
    s->pen_count = count;
    ui->hub->shape_bytes += count * sizeof(*pens);
    return pens;
}
