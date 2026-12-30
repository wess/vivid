#include "../internal.h"

typedef struct {
    Vivid *ui;
    const VvText *text;
    VividRect clip;
    VividColor ink;
    const VividNode *node;
    bool sorted;
    float x, baseline;
    float base;
} Pen;

bool vv_spans_sorted(const VividText *t) {
    for (size_t i = 1; i < t->span_count; ++i)
        if (t->spans[i].start < t->spans[i - 1].start || t->spans[i].end < t->spans[i - 1].end) return false;
    return true;
}

static const VividSpan *span_near(const VvText *t, size_t at, size_t *next) {
    size_t low = 0, high = t->style.span_count;
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        if (t->style.spans[middle].start > at) high = middle;
        else low = middle + 1;
    }
    const VividSpan *found = low && t->style.spans[low - 1].end > at ? &t->style.spans[low - 1] : NULL;
    if (low < t->style.span_count) *next = t->style.spans[low].start;
    if (found && found->end < *next) *next = found->end;
    return found;
}

static const VividSpan *span_at(const VvText *t, size_t at, size_t *next) {
    const VividSpan *found = NULL;
    for (size_t i = 0; i < t->style.span_count; ++i) {
        const VividSpan *s = &t->style.spans[i];
        if (s->start > at) { if (s->start < *next) *next = s->start; continue; }
        if (s->end > at) { found = s; if (s->end < *next) *next = s->end; }
    }
    return found;
}

static const VvSprite *sprite(Vivid *ui, VvGlyph *g, unsigned quarter) {
    const VvHub *hub = ui->hub;
    if (g->epoch == hub->epoch && g->quarter == quarter) return &hub->sprites[g->sprite];
    const VvSprite *s = vv_glyph(ui, g->font, g->glyph, quarter);
    if (!s || !s->ready) return s;
    g->sprite = (uint32_t)(s - hub->sprites);
    g->epoch = hub->epoch;
    g->quarter = (uint8_t)quarter;
    return s;
}

static void glyph(Pen *p, VvGlyph *g, float x, uint32_t ink) {
    Vivid *ui = p->ui;
    const float scale = ui->scale, px = x * scale + g->x, whole = floorf(px);
    const VvSprite *s = sprite(ui, g, (unsigned)((px - whole) * 4) & 3);
    if (!s || !s->width) return;
    const float top = p->base - roundf(g->y) + (float)s->y;
    const VividRect r = {(whole + (float)s->x) / scale, top / scale, (float)s->width / scale,
                         (float)s->height / scale};
    const VividRect *c = &p->clip;
    if (r.x >= c->x + c->w || r.y >= c->y + c->h || r.x + r.w <= c->x || r.y + r.h <= c->y) return;
    VvInstance *in = vv_instance_add(ui, s->color ? VV_COLORS : VV_MASKS);
    if (!in) return;
    memset(in, 0, sizeof(*in));
    in->rect = r;
    in->clip = *c;
    memcpy(in->uv, &s->uv, sizeof(in->uv));
    in->params[1] = s->color ? VV_KIND_IMAGE : VV_KIND_MASK;
    in->fill = s->color ? ink | 0xffffff : ink;
}

static void bar(Pen *p, float x, float y, float w, float h, VividColor color, float radius) {
    if (w <= 0 || color.a <= 0) return;
    vv_instance(p->ui, (VvInstance){.rect = {x, y, w, h}, .clip = p->clip,
        .corners = {radius, radius, radius, radius}, .fill = vv_pack(color, p->ui->paint_fade)}, VV_MASKS);
}

static void wave(Pen *p, float x, float y, float w, float thick, VividColor color) {
    const float step = 2 * thick, height = thick;
    for (float at = 0; at < w; at += step) {
        const float up = ((int)(at / step) & 1) ? height : -height;
        const VividPoint a = {x + at, y - up}, b = {x + fminf(at + step, w), y + up};
        vv_instance(p->ui, (VvInstance){.rect = {a.x - thick, y - 2 * thick, step + 2 * thick, 4 * thick},
            .clip = p->clip, .borders = {a.x, a.y, b.x, b.y}, .params = {0, VV_KIND_LINE, 0, thick},
            .fill = vv_pack(color, p->ui->paint_fade)}, VV_MASKS);
    }
}

static void decorate(Pen *p, float x, float w, bool under, bool strike, bool wavy,
                     float width, VividColor color) {
    const float px = 1 / p->ui->scale;
    const float thick = fmaxf(px, roundf((width > 0 ? width : p->text->style.size / 14) * p->ui->scale) * px);
    if (wavy) wave(p, x, p->baseline + p->text->descent * 0.5f, w, fmaxf(width, 1), color);
    else if (under) bar(p, x, roundf((p->baseline + p->text->descent * 0.4f) / px) * px, w, thick, color, 0);
    if (strike) bar(p, x, roundf((p->baseline - p->text->ascent * 0.3f) / px) * px, w, thick, color, 0);
}

static void line_paint(Pen *p, const VvLine *line) {
    const VvText *t = p->text;
    const VvShape *s = line->shape;
    const float scale = p->ui->scale;
    const bool under = p->node && p->node->underline, strike = p->node && p->node->strike;
    const float from = p->x + line->lead / scale;
    float x = from;
    for (unsigned pass = t->style.span_count ? 0 : 1; pass < 2; ++pass) {
        x = from;
        for (unsigned g = line->first; g < line->last;) {
            size_t next = SIZE_MAX;
            const size_t at = line->base + s->glyphs[g].cluster;
            const VividSpan *span = !t->style.span_count ? NULL : p->sorted ? span_near(t, at, &next) :
                span_at(t, at, &next);
            const VividColor ink = span && span->ink.a > 0 ? span->ink : p->ink;
            const uint32_t packed = vv_pack(ink, p->ui->paint_fade);
            const float start = x;
            for (; g < line->last; ++g) {
                const size_t cluster = line->base + s->glyphs[g].cluster;
                if (cluster >= next || (s->mixed && t->style.span_count && cluster < at)) break;
                if (pass && !s->glyphs[g].space) glyph(p, &s->glyphs[g], x, packed);
                x += s->glyphs[g].advance / scale;
            }
            if (!pass && span && span->fill.a > 0)
                bar(p, start - (span->code ? 2 : 0), p->baseline - t->ascent - 1,
                    x - start + (span->code ? 4 : 0), t->ascent + t->descent + 2, span->fill,
                    span->code ? 3 : 0);
            if (pass && (under || strike || (span && (span->underline || span->strike || span->wavy)))) {
                const VividColor color = span && span->line.a > 0 ? span->line : ink;
                decorate(p, start, x - start, under || (span && span->underline),
                    strike || (span && span->strike), span && span->wavy, span ? span->line_width : 0, color);
            }
        }
    }
    if (line->lead > 0) x = p->x;
    if (line->cut && t->dots)
        for (unsigned g = 0; g < t->dots->count; ++g) {
            glyph(p, &t->dots->glyphs[g], x, vv_pack(p->ink, p->ui->paint_fade));
            x += t->dots->glyphs[g].advance / scale;
        }
}

void vv_text_paint(Vivid *ui, const VvText *t, VividPoint at, float width, VividRect clip,
                   VividColor ink, const VividNode *node) {
    if (clip.w <= 0 || clip.h <= 0) return;
    Pen p = {.ui = ui, .text = t, .clip = clip, .ink = ink, .node = node,
        .sorted = vv_spans_sorted(&t->style)};
    const float lead = (t->line - t->ascent - t->descent) / 2 + t->ascent;
    unsigned first = 0;
    if (clip.y > at.y + t->line) first = (unsigned)((clip.y - at.y) / t->line) - 1;
    for (unsigned i = first; i < t->count; ++i) {
        const VvLine *line = &t->lines[i];
        const float top = at.y + (float)i * t->line;
        if (top > clip.y + clip.h) break;
        const float extra = fmaxf(0, width - line->width);
        const VividTextAlign align = t->style.align;
        const bool rtl = line->shape->rtl && align == VV_TEXT_START;
        p.x = at.x + (align == VV_TEXT_CENTER ? extra / 2 : align == VV_TEXT_END || rtl ? extra : 0);
        p.baseline = top + lead;
        p.base = roundf(p.baseline * ui->scale);
        line_paint(&p, line);
    }
}
