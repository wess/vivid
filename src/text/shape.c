#include "../internal.h"

enum { RUNS = 256, CACHE = 4 * 1024 * 1024 };

VvGlyph *vv_glyphs_push(VvGlyphs *glyphs) {
    if (!vv_reserve((void **)&glyphs->items, &glyphs->capacity, (size_t)glyphs->count + 1,
                    sizeof(*glyphs->items), 1u << 24)) return NULL;
    VvGlyph *g = &glyphs->items[glyphs->count++];
    memset(g, 0, sizeof(*g));
    return g;
}

static void drop(VvHub *hub, VvShape *s) {
    hub->shape_bytes -= sizeof(*s) + s->bytes + 1 + s->count * sizeof(*s->glyphs) +
        s->pen_count * sizeof(*s->pens);
    free(s->pens);
    free(s->text);
    free(s->glyphs);
    free(s);
}

static void insert(VvShape **shapes, unsigned capacity, VvShape *s) {
    unsigned i = (unsigned)s->hash & (capacity - 1);
    while (shapes[i]) i = (i + 1) & (capacity - 1);
    shapes[i] = s;
}

static void keep(const VvShape *s, uint64_t frame) { if (s) ((VvShape *)(uintptr_t)s)->used = frame; }

/* Other windows still use the shapes of their last frame. */
static void hold(const Vivid *ui) {
    for (unsigned w = 0; w < ui->hub->window_count; ++w) {
        const Vivid *other = ui->hub->windows[w];
        if (other == ui) continue;
        for (VividId id = 1; id <= other->count; ++id) {
            const VvText *t = other->nodes[id].text;
            if (!t) continue;
            for (unsigned i = 0; i < t->paragraphs; ++i) keep(t->shapes[i], ui->hub->frame);
            for (unsigned i = 0; i < t->count; ++i) keep(t->lines[i].shape, ui->hub->frame);
            keep(t->dots, ui->hub->frame);
        }
    }
}

void vv_shapes_sweep(Vivid *ui) {
    VvHub *hub = ui->hub;
    if (hub->frame % 32 && hub->shape_bytes < CACHE) return;
    hold(ui);
    const uint64_t age = hub->shape_bytes < CACHE ? 240 : 2;
    unsigned live = 0, capacity = 64;
    for (unsigned i = 0; i < hub->shape_capacity; ++i) {
        VvShape *s = hub->shapes[i];
        if (!s) continue;
        if (hub->frame - s->used > age) { drop(hub, s); hub->shapes[i] = NULL; }
        else live++;
    }
    if (live == hub->shape_count) return;
    while (capacity < live * 2 + 2) capacity *= 2;
    VvShape **shapes = calloc(capacity, sizeof(*shapes));
    if (!shapes) { hub->shape_count = live; return; }
    for (unsigned i = 0; i < hub->shape_capacity; ++i)
        if (hub->shapes[i]) insert(shapes, capacity, hub->shapes[i]);
    free(hub->shapes);
    hub->shapes = shapes;
    hub->shape_capacity = capacity;
    hub->shape_count = live;
}

void vv_shapes_free(VvHub *hub) {
    for (unsigned i = 0; i < hub->shape_capacity; ++i) if (hub->shapes[i]) drop(hub, hub->shapes[i]);
    free(hub->shapes);
    hub->shapes = NULL;
    hub->shape_count = hub->shape_capacity = 0;
}

static float pixels(const Vivid *ui, float size) {
    return vv_clamp(size * ui->scale, 1, VV_GLYPH_SIDE * 0.75f);
}

static unsigned split(Vivid *ui, const VividText *t, size_t offset, size_t bytes,
                      VvFontRun *runs, unsigned most) {
    const float px = pixels(ui, t->size);
    const unsigned base = vv_font_open(ui->hub->fonts, &(VvWish){t->font, t->features,
        t->weight, t->italic, px});
    unsigned count = 0;
    size_t at = 0;
    for (size_t i = 0; i < t->span_count && at < bytes && count + 2 < most; ++i) {
        const VividSpan *s = &t->spans[i];
        if (!s->font && !s->features && !s->weight && !s->bold && !s->italic && !s->code) continue;
        if (s->end <= offset + at || s->start >= offset + bytes || s->end <= s->start) continue;
        const size_t from = s->start > offset + at ? s->start - offset : at;
        const size_t to = s->end - offset < bytes ? s->end - offset : bytes;
        if (from > at) runs[count++] = (VvFontRun){(uint32_t)(from - at), base};
        const unsigned weight = s->weight ? s->weight :
            s->bold ? (t->weight > 700 ? t->weight : 700) : t->weight;
        const unsigned font = vv_font_open(ui->hub->fonts, &(VvWish){
            s->font ? s->font : s->code ? VV_MONO : t->font, s->features ? s->features : t->features, weight,
            s->italic || t->italic, px});
        runs[count++] = (VvFontRun){(uint32_t)(to - from), font};
        at = to;
    }
    if (at < bytes || !count) runs[count++] = (VvFontRun){(uint32_t)(bytes - at), base};
    return count;
}

static VvShape *shape_new(Vivid *ui, uint64_t hash, const char *text, size_t bytes,
                          const VvFontRun *runs, unsigned count) {
    VvShape *s = calloc(1, sizeof(*s));
    if (!s) return NULL;
    s->hash = hash;
    s->bytes = (unsigned)bytes;
    s->text = malloc(bytes + 1);
    if (!s->text) { free(s); return NULL; }
    memcpy(s->text, text, bytes);
    s->text[bytes] = 0;
    VvGlyphs glyphs = {0};
    if (bytes && !vv_font_shape(ui->hub->fonts, s->text, bytes, runs, count, &glyphs)) glyphs.count = 0;
    for (unsigned i = 0; i < glyphs.count; ++i) {
        VvGlyph *g = &glyphs.items[i];
        if (g->cluster >= bytes) g->cluster = (uint32_t)bytes - 1;
        const unsigned char c = (unsigned char)s->text[g->cluster];
        g->space = c == ' ' || c == '\t' || c == '\r';
        if (c == '\t') {
            VvFontMetrics m;
            vv_font_metrics(ui->hub->fonts, runs[0].font, &m);
            const float width = 1.1f * (m.ascent + m.descent);
            g->advance = width;
        }
        s->width += g->advance;
        s->mixed |= g->rtl || (i && g->cluster < g[-1].cluster);
    }
    s->rtl = s->mixed && vv_rtl(s->text, bytes);
    for (unsigned i = 0; i < count; ++i) {
        VvFontMetrics m;
        vv_font_metrics(ui->hub->fonts, runs[i].font, &m);
        s->ascent = fmaxf(s->ascent, m.ascent);
        s->descent = fmaxf(s->descent, m.descent);
    }
    s->glyphs = glyphs.items;
    s->count = glyphs.count;
    if (glyphs.count) {
        VvGlyph *fit = realloc(s->glyphs, glyphs.count * sizeof(*fit));
        if (fit) s->glyphs = fit;
    }
    return s;
}

const VvShape *vv_shape(Vivid *ui, const char *text, size_t bytes, const VividText *t, size_t offset) {
    VvHub *hub = ui->hub;
    if (bytes > UINT32_MAX / 2) bytes = UINT32_MAX / 2;
    VvFontRun few[RUNS], *runs = few;
    unsigned most = RUNS;
    const size_t needed = (t->span_count < bytes ? t->span_count : bytes) * 2 + 3;
    if (needed > RUNS) {
        VvFontRun *many = vv_alloc(&ui->arena, needed * sizeof(*many));
        if (many) { runs = many; most = (unsigned)needed; }
    }
    const unsigned count = split(ui, t, offset, bytes, runs, most);
    const uint64_t hash = vv_hash(vv_hash(count, runs, count * sizeof(*runs)), text, bytes);
    if (hub->shape_capacity)
        for (unsigned i = (unsigned)hash & (hub->shape_capacity - 1); hub->shapes[i];
             i = (i + 1) & (hub->shape_capacity - 1)) {
            VvShape *s = hub->shapes[i];
            if (s->hash == hash && s->bytes == bytes && !memcmp(s->text, text, bytes)) {
                s->used = hub->frame;
                return s;
            }
        }
    if ((hub->shape_count + 1) * 2 > hub->shape_capacity) {
        const unsigned capacity = hub->shape_capacity ? hub->shape_capacity * 2 : 64;
        VvShape **shapes = calloc(capacity, sizeof(*shapes));
        if (!shapes) { ui->overflow = true; return NULL; }
        for (unsigned i = 0; i < hub->shape_capacity; ++i)
            if (hub->shapes[i]) insert(shapes, capacity, hub->shapes[i]);
        free(hub->shapes);
        hub->shapes = shapes;
        hub->shape_capacity = capacity;
    }
    VvShape *s = shape_new(ui, hash, text, bytes, runs, count);
    if (!s) { ui->overflow = true; return NULL; }
    s->used = hub->frame;
    hub->shape_bytes += sizeof(*s) + s->bytes + 1 + s->count * sizeof(*s->glyphs);
    hub->shape_count++;
    insert(hub->shapes, hub->shape_capacity, s);
    return s;
}
