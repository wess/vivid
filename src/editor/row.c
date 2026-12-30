#include "view.h"

static const char bullet[] = "\xe2\x80\xa2";

typedef struct { Vivid *ui; VividSpan *items; size_t count, capacity, start, end; } Spans;

static void collect(void *sink, VividSpan span) {
    Spans *s = sink;
    if (span.end <= s->start || span.start >= s->end || span.end <= span.start) return;
    if (s->count == s->capacity) {
        const size_t capacity = s->capacity ? s->capacity * 2 : 16;
        VividSpan *items = capacity <= 65536 ? vv_alloc(&s->ui->arena, capacity * sizeof(*items)) : NULL;
        if (!items) return;
        if (s->count) memcpy(items, s->items, s->count * sizeof(*items));
        s->items = items;
        s->capacity = capacity;
    }
    span.start = span.start > s->start ? span.start - s->start : 0;
    span.end = (span.end < s->end ? span.end : s->end) - s->start;
    s->items[s->count++] = span;
}

static bool mask(Vivid *ui, const VividEditor *e, VvShown *r) {
    const char *text = e->text + r->start;
    size_t count = 0;
    for (size_t at = 0; at < r->bytes; at = vv_grapheme_next(text, r->bytes, at)) count++;
    char *dots = vv_alloc(&ui->arena, count * 3 + 1);
    VvPart *parts = vv_alloc(&ui->arena, (count + 1) * sizeof(*parts));
    if (!dots || !parts || r->bytes > UINT32_MAX / 3) return false;
    size_t at = 0;
    for (size_t i = 0; i < count; ++i) {
        const size_t next = vv_grapheme_next(text, r->bytes, at);
        parts[i] = (VvPart){(uint32_t)at, (uint32_t)i * 3, (uint32_t)(next - at), 3};
        memcpy(dots + i * 3, bullet, 3);
        at = next;
    }
    dots[count * 3] = 0;
    r->look = (VvLook){.text = dots, .parts = parts, .part_count = count};
    return true;
}

static void mark(Vivid *ui, const VividEditor *e, VvShown *r) {
    const size_t end = r->start + r->bytes;
    if (!e->marking || e->marked.anchor >= end || e->marked.head <= r->start) return;
    const size_t low = e->marked.anchor > r->start ? e->marked.anchor - r->start : 0;
    const size_t high = (e->marked.head < end ? e->marked.head : end) - r->start;
    VividSpan *spans = vv_alloc(&ui->arena, (r->look.span_count + 1) * sizeof(*spans));
    if (!spans) return;
    if (r->look.span_count) memcpy(spans, r->look.spans, r->look.span_count * sizeof(*spans));
    spans[r->look.span_count++] = (VividSpan){.start = vv_row_shown(r, low),
        .end = vv_row_shown(r, high), .underline = true};
    r->look.spans = spans;
}

static bool look(Vivid *ui, VividId id, const VvView *v, const VividEditor *e, bool measure, VvShown *r) {
    if (vv_masked(e)) return mask(ui, e, r);
    ui->arena.secret |= e->options.secret;
    const void *theme = vv_theme_of(ui, id);
    if (vv_view_dressed(ui, v)) v->dress.line(ui, e, r->line, measure, &r->look, v->dress.context);
    else if (e->highlight && r->bytes && !measure) {
        Spans s = {.ui = ui, .start = r->start, .end = r->start + r->bytes};
        e->highlight(e, s.start, s.end, collect, &s, e->highlight_context);
        r->look.spans = s.items;
        r->look.span_count = s.count;
    }
    ui->theme = theme;
    if (!r->look.text) r->look.text = vv_string(&ui->arena, e->text + r->start, r->bytes);
    mark(ui, e, r);
    return r->look.text != NULL;
}

bool vv_view_row(Vivid *ui, VividId id, size_t line, float width, VvShown *r) {
    const VividNode *d = &ui->nodes[id].desc;
    const VividEditor *e = d->editor;
    VvView *v = vv_view(ui, id);
    if (!v) return false;
    const size_t start = vivid_editor_line_start(e, line);
    *r = (VvShown){.line = line, .start = start, .bytes = vivid_editor_line_end(e, line) - start};
    if (!look(ui, id, v, e, v->measuring || width < 0, r)) { ui->overflow = true; return false; }
    const VvLook *l = &r->look;
    VividText style = vv_node_style(d);
    style.text = l->text;
    style.spans = l->spans;
    style.span_count = l->span_count;
    style.wrap = vv_view_wraps(ui, id);
    style.max_lines = 0;
    style.ellipsis = false;
    if (l->font) style.font = l->font;
    if (l->weight) style.weight = l->weight;
    if (l->size > 0) style.size = l->size;
    if (l->line_height > 0) style.line_height = l->line_height;
    r->room = style.wrap ? fmaxf(0, width - l->left - l->right) : -1;
    r->text = vv_text(ui, &style);
    if (!r->text) return false;
    vv_text_wrap(ui, r->text, r->room);
    r->height = fmaxf(1, l->above + l->below + r->text->line * (float)r->text->count);
    if (v->width == width && width >= 0) vv_view_measured(ui, v, line, r->height);
    if (!style.wrap) {
        r->room = fmaxf(0, width - l->left - l->right);
        const float wide = r->text->width + l->left + l->right;
        if (v->wide_revision == e->revision && wide > v->wide + 0.5f) {
            v->wide = wide;
            vv_view_again(ui, v);
        }
    }
    return true;
}

static size_t part_at(const VvShown *r, size_t offset, bool shown) {
    size_t low = 0, high = r->look.part_count;
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        const VvPart *p = &r->look.parts[middle];
        if ((shown ? p->shown : p->source) <= offset) low = middle + 1;
        else high = middle;
    }
    return low ? low - 1 : r->look.part_count;
}

size_t vv_row_shown(const VvShown *r, size_t offset) {
    if (!r->look.parts) return offset < r->bytes ? offset : r->bytes;
    const size_t i = part_at(r, offset, false);
    if (i == r->look.part_count) return 0;
    const VvPart *p = &r->look.parts[i];
    const size_t into = offset - p->source;
    if (into >= p->source_bytes) return p->shown + p->shown_bytes;
    return p->shown + (p->source_bytes == p->shown_bytes ? into : 0);
}

size_t vv_row_source(const VvShown *r, size_t shown) {
    if (!r->look.parts) return shown < r->bytes ? shown : r->bytes;
    size_t i = part_at(r, shown, true);
    if (i == r->look.part_count) return r->bytes;
    const VvPart *p = &r->look.parts[i];
    const size_t into = shown - p->shown;
    if (into >= p->shown_bytes) return i + 1 == r->look.part_count ? r->bytes : p->source + p->source_bytes;
    if (p->source_bytes == p->shown_bytes) return p->source + into;
    return p->source + (into * 2 > p->shown_bytes ? p->source_bytes : 0);
}

void vv_row_bands(Vivid *ui, const VvShown *r, VividPoint at, size_t from, size_t to,
                  VvBand each, void *context) {
    const VvText *t = r->text;
    const bool newline = to > r->bytes;
    const size_t start = vv_row_shown(r, from), end = vv_row_shown(r, newline ? r->bytes : to);
    unsigned first = 0;
    for (unsigned high = t->count; first < high;) {
        const unsigned middle = first + (high - first) / 2;
        if (t->lines[middle].end < start) first = middle + 1;
        else high = middle;
    }
    for (unsigned i = first; i < t->count && t->lines[i].start <= end; ++i) {
        const VvLine *line = &t->lines[i];
        const bool last = i + 1 == t->count;
        if (start > line->end || (start == line->end && !last)) continue;
        const size_t a = start > line->start ? start : line->start, b = end < line->end ? end : line->end;
        const float extra = fmaxf(0, r->room - line->width);
        const float left = t->style.align == VV_TEXT_CENTER ? extra / 2 : t->style.align == VV_TEXT_END ||
                           (line->shape->rtl && t->style.align == VV_TEXT_START) ? extra : 0;
        const float x = vv_line_offset(ui, line, a), y = vv_line_offset(ui, line, b);
        const float w = fabsf(x - y) + (newline && last ? t->style.size * 0.4f : 0);
        if (w <= 0) continue;
        each(ui, (VividRect){at.x + r->look.left + left + fminf(x, y),
                             at.y + r->look.above + (float)i * t->line, w, t->line}, context);
    }
}
