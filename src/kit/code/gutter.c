#include "code.h"

enum { PAD = 10, DOT = 6 };

float vv_gutter_width(const VvCode *c) {
    unsigned digits = 1;
    for (size_t n = c->editor->lines; n >= 10; n /= 10) digits++;
    return ceilf((float)(digits < 2 ? 2 : digits) * c->cell) + PAD * 2;
}

typedef struct { const VvCode *c; VividRect bounds; size_t line; bool focused; } Gutter;

static bool row(Vivid *ui, const VvShown *r, VividPoint at, void *context) {
    const Gutter *g = context;
    const VvCode *c = g->c;
    char number[24];
    snprintf(number, sizeof(number), "%zu", r->line + 1);
    const VividText text = {.text = number, .size = c->size, .line_height = c->row / c->size,
        .font = vv_mono(vivid_theme(ui)), .align = VV_TEXT_END};
    const bool current = g->focused && r->line == g->line;
    vivid_draw_text(ui, (VividPoint){g->bounds.x + PAD, at.y}, &text, g->bounds.w - PAD * 2,
        current ? c->gutter_active : c->gutter);
    int worst = -1;
    for (size_t i = vv_problem_from(c, r->line); i < c->problem_count && c->problems[i].about.line == r->line;
        ++i)
        if (worst < 0 || (int)c->problems[i].about.severity < worst) worst = c->problems[i].about.severity;
    if (worst >= 0)
        vivid_draw_circle(ui, (VividPoint){g->bounds.x + 1 + DOT / 2.0f, at.y + c->row / 2},
            DOT / 2.0f, c->severities[worst]);
    return true;
}

static void paint(Vivid *ui, VividRect bounds, void *context) {
    VvCode *c = context;
    const VividId id = vv_lookup(ui, c->key);
    if (!id || !ui->nodes[id].desc.editor) return;
    Gutter g = {c, bounds, vivid_editor_line_at(c->editor, c->editor->selection.head),
        vv_code_focused(ui, c)};
    vv_view_each(ui, id, vv_paint_clip(ui), row, &g);
}

static void select_to(VvCode *c, size_t line) {
    VividEditor *e = c->editor;
    const size_t first = line < c->drag ? line : c->drag, last = line < c->drag ? c->drag : line;
    const size_t start = vivid_editor_line_start(e, first),
        end = last + 1 < e->lines ? vivid_editor_line_start(e, last + 1) : e->bytes;
    vivid_editor_select(e, line < c->drag ? end : start, line < c->drag ? start : end);
}

static bool handle(Vivid *ui, const VividEvent *event, void *context) {
    VvCode *c = context;
    const VividId id = vv_lookup(ui, c->key);
    if (!id) return false;
    if (event->kind == VV_WHEEL) {
        const VividKey key = vv_code_scroll(c->key);
        const VividPoint at = vivid_scroll_offset(ui, key), limit = vivid_scroll_limit(ui, key);
        const float y = vv_clamp(at.y + event->dy, 0, limit.y);
        if (y == at.y) return false;
        vivid_scroll_set(ui, key, (VividPoint){at.x, y});
        return true;
    }
    const bool down = event->kind == VV_POINTER_DOWN && event->button == VV_PRIMARY;
    if (!down && event->kind != VV_DRAG) return false;
    float top;
    const VividRect inner = vv_view_inner(ui, id);
    const size_t line = vv_view_line_at(ui, id, event->y - inner.y, inner.w, &top);
    if (down) {
        vv_focus(ui, id, false);
        c->drag = event->modifiers & VV_SHIFT ? vivid_editor_line_at(c->editor, c->editor->selection.anchor) :
            line;
    }
    select_to(c, line);
    vv_code_touch(ui, c, c->editor->revision, !down);
    return true;
}

void vv_gutter(Vivid *ui, VividId parent, VvCode *c, float width) {
    const VividTheme *t = vivid_theme(ui);
    VV_NODE(ui, parent, .id = vivid_subkey(c->key, "gutter"), .label = "Line numbers", .width = width,
        .rigid = true, .self = VV_SELF_STRETCH, .clip = true, .borders = {0, 1, 0, 0}, .outline = t->border,
        .paint = paint, .paint_context = c, .handler = handle, .context = c, .focusable = true,
        .tab_index = VV_KEEP_FOCUS, .no_ring = true, .cursor = VV_CURSOR_ARROW, .disabled = c->wire.disabled);
}
