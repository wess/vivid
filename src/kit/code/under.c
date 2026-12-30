#include "code.h"

typedef struct { VvCode *c; VividRect bounds; size_t line, low, high; bool focused; } Under;
typedef struct { VividColor color, edge; } Box;

static void box(Vivid *ui, VividRect r, void *context) {
    const Box *b = context;
    vivid_draw_quad(ui, (VividQuad){.rect = r, .fill = b->color, .outline = b->edge,
        .border = b->edge.a > 0, .radius = 2});
}

static void wave(Vivid *ui, VividRect r, void *context) {
    const VividColor *color = context;
    enum { POINTS = 256 };
    const float step = 2.5f, high = 1.25f, y = r.y + r.h - 2.5f;
    const VividRect clip = vv_paint_clip(ui);
    float x = r.x, end = fminf(r.x + r.w, clip.x + clip.w);
    if (x < clip.x) x += floorf((clip.x - x) / (2 * step)) * 2 * step;
    VividPoint points[POINTS];
    for (bool up = false; x < end;) {
        size_t n = 0;
        for (; n < POINTS; x += step, up = !up) {
            points[n++] = (VividPoint){fminf(x, end), y + (up ? -high : high)};
            if (x >= end) break;
        }
        if (n < 2) return;
        vivid_draw_polyline(ui, points, n, 1, *color);
        if (n < POINTS) return;
        x -= step;
        up = !up;
    }
}

static void range(Vivid *ui, const VvShown *r, VividPoint at, size_t start, size_t end,
                  VvBand band, void *context) {
    if (end <= r->start || start > r->start + r->bytes) return;
    vv_row_bands(ui, r, at, start > r->start ? start - r->start : 0, end - r->start, band, context);
}

static void problems(Vivid *ui, const VvCode *c, const VvShown *r, VividPoint at) {
    for (size_t i = vv_problem_from(c, r->line); i < c->problem_count && c->problems[i].about.line == r->line;
            ++i) {
        const VividRange span = vv_problem_range(c, &c->problems[i]);
        VividColor color = c->severities[c->problems[i].about.severity];
        if (span.anchor < span.head) { range(ui, r, at, span.anchor, span.head, wave, &color); continue; }
        const VividRect caret = vv_text_caret(ui, r->text, r->room, vv_row_shown(r, span.anchor - r->start));
        wave(ui, (VividRect){at.x + r->look.left + caret.x, at.y + r->look.above + caret.y, c->cell, caret.h},
            &color);
    }
}

static bool row(Vivid *ui, const VvShown *r, VividPoint at, void *context) {
    const Under *u = context;
    const VvCode *c = u->c;
    if (u->focused && r->line == u->line && u->low == u->high)
        vivid_draw_rect(ui, (VividRect){u->bounds.x, at.y, u->bounds.w, r->height}, c->active, 0);
    for (size_t i = 0; i < c->mark_count; ++i) {
        Box b = {.color = c->marks[i].color};
        range(ui, r, at, c->marks[i].start, c->marks[i].end, box, &b);
    }
    const VvFind *f = &c->find;
    const size_t size = f->open && f->query ? vivid_editor_length(f->query) : 0;
    const char *text = c->editor->text + r->start, *needle = size ? vivid_editor_text(f->query) : "";
    for (size_t i = 0; size && (i = vv_find_text(text, r->bytes, needle, size, i, f->cased)) != SIZE_MAX;
            i += size) {
        const size_t start = r->start + i;
        Box b = {.color = start == u->low && start + size == u->high ? c->match_now : c->match};
        range(ui, r, at, start, start + size, box, &b);
    }
    if (u->focused && c->pair.found) {
        const VividColor bad = c->severities[VV_SEVERITY_ERROR];
        Box b = {vivid_alpha(c->pair.matched ? c->bracket : bad, 0.12f),
            vivid_alpha(c->pair.matched ? c->bracket : bad, 0.7f)};
        range(ui, r, at, c->pair.at, c->pair.at + 1, box, &b);
        if (c->pair.matched) range(ui, r, at, c->pair.other, c->pair.other + 1, box, &b);
    }
    problems(ui, c, r, at);
    return true;
}

void vv_code_under(Vivid *ui, VividRect bounds, void *context) {
    VvCode *c = context;
    const VividId id = vv_lookup(ui, c->key);
    if (!id || !ui->nodes[id].desc.editor) return;
    const VividEditor *e = c->editor;
    Under u = {c, bounds, vivid_editor_line_at(e, e->selection.head), vv_low(e->selection),
        vv_high(e->selection), vv_code_focused(ui, c)};
    vv_view_each(ui, id, vv_paint_clip(ui), row, &u);
}
