#include "code.h"

enum { MESSAGE = 360 };
static const double delay = 0.35;

static int order(const void *a, const void *b) {
    const VvProblem *p = a, *q = b;
    if (p->about.line != q->about.line) return p->about.line < q->about.line ? -1 : 1;
    if (p->about.start != q->about.start) return p->about.start < q->about.start ? -1 : 1;
    return p->index < q->index ? -1 : p->index > q->index;
}

void vv_problems(Vivid *ui, VvCode *c, const VividDiagnostic *diagnostics, size_t count) {
    c->problems = NULL;
    c->problem_count = 0;
    VvProblem *all = diagnostics && count && count < SIZE_MAX / sizeof(*all) ? vv_alloc(&ui->arena,
        count * sizeof(*all)) : NULL;
    if (!all) { c->hover = 0; return; }
    size_t n = 0;
    bool sorted = true;
    for (size_t i = 0; i < count; ++i) {
        if (diagnostics[i].line >= c->editor->lines) continue;
        all[n] = (VvProblem){diagnostics[i], i};
        if ((unsigned)all[n].about.severity > VV_SEVERITY_HINT) all[n].about.severity = VV_SEVERITY_ERROR;
        sorted &= !n || order(&all[n - 1], &all[n]) < 0;
        n++;
    }
    if (!sorted) qsort(all, n, sizeof(*all), order);
    c->problems = all;
    c->problem_count = n;
    if (c->hover > n) c->hover = 0;
}

size_t vv_problem_from(const VvCode *c, size_t line) {
    size_t low = 0, high = c->problem_count;
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        if (c->problems[middle].about.line < line) low = middle + 1;
        else high = middle;
    }
    return low;
}

VividRange vv_problem_range(const VvCode *c, const VvProblem *p) {
    const VividEditor *e = c->editor;
    const size_t start = vivid_editor_line_start(e, p->about.line),
        bytes = vivid_editor_line_end(e, p->about.line) - start;
    size_t from = p->about.start < bytes ? p->about.start : bytes,
        to = p->about.end < bytes ? p->about.end : bytes;
    if (p->about.start >= p->about.end) {
        from = vv_lines_blank(e->text + start, bytes, 1, NULL);
        to = bytes;
    }
    return (VividRange){vv_snap(e, start + from), vv_snap(e, start + to)};
}

bool vv_problem_next(VvCode *c, bool back) {
    if (!c->problem_count) return false;
    const size_t caret = c->editor->selection.head;
    size_t found = back ? c->problem_count - 1 : 0;
    if (back) {
        for (size_t i = c->problem_count; i--;) if (vv_problem_range(c, &c->problems[i]).anchor < caret) {
            found = i;
            break;
        }
    } else for (size_t i = 0;
    i < c->problem_count;
    ++i) if (vv_problem_range(c, &c->problems[i]).anchor > caret) { found = i;
    break;
    }
    const size_t at = vv_problem_range(c, &c->problems[found]).anchor;
    vivid_editor_select(c->editor, at, at);
    return true;
}

typedef struct { VividPoint at; float least; bool inside; } Probe;

static void probe(Vivid *ui, VividRect r, void *context) {
    (void)ui;
    Probe *p = context;
    if (p->at.x >= r.x && p->at.x < r.x + fmaxf(r.w, p->least) && p->at.y >= r.y && p->at.y < r.y + r.h)
        p->inside = true;
}

void vv_problem_hover(Vivid *ui, VvCode *c, const VividEvent *event) {
    const VividId id = c->problem_count && event->kind == VV_POINTER_MOVE ? vv_lookup(ui, c->key) : 0;
    size_t found = 0;
    const VvArenaMark mark = vv_mark(&ui->arena);
    if (id && ui->nodes[id].desc.editor) {
        const VividRect inner = vv_view_inner(ui, id);
        float top;
        VvShown r;
        const size_t line = vv_view_line_at(ui, id, event->y - inner.y, inner.w, &top);
        size_t i = vv_problem_from(c, line);
        if (i < c->problem_count && c->problems[i].about.line == line &&
            vv_view_row(ui, id, line, inner.w, &r))
            for (; i < c->problem_count && c->problems[i].about.line == line; ++i) {
                const VividRange span = vv_problem_range(c, &c->problems[i]);
                Probe p = {{event->x, event->y}, c->cell, false};
                vv_row_bands(ui, &r, (VividPoint){inner.x, inner.y + top}, span.anchor - r.start,
                    span.head - r.start, probe, &p);
                if (p.inside &&
                        (!found || c->problems[i].about.severity < c->problems[found - 1].about.severity))
                    found = i + 1;
            }
    }
    vv_rewind(&ui->arena, mark);
    if (found == c->hover) return;
    c->hover = found;
    c->hover_at = (VividPoint){event->x, event->y};
    c->hover_since = vv_clock(ui);
    ui->dirty = true;
}

static const char *icon_of(VividSeverity severity) {
    static const char *const icons[] = {"circle-x", "triangle-alert", "info", "lightbulb"};
    return icons[severity];
}

void vv_problem_popup(Vivid *ui, VividId parent, VvCode *c) {
    if (!c->hover) return;
    if (vivid_time(ui) < c->hover_since + delay) { vivid_animate_at(ui, c->hover_since + delay); return; }
    const VvProblem *p = &c->problems[c->hover - 1];
    if (!p->about.message || !*p->about.message) return;
    const VividTheme *t = vivid_theme(ui);
    VividNode n = vv_panel(ui, parent, vivid_subkey(c->key, "problem"));
    n.role = VV_TOOLTIP;
    n.hit = VV_HIT_NONE;
    n.focusable = false;
    n.flow = VV_ROW;
    n.gap = 8;
    n.align = VV_START;
    n.pad = (VividEdges){6, 10, 6, 8};
    n.anchor = VV_AT_POINT;
    n.x = c->hover_at.x;
    n.y = c->hover_at.y + 14;
    const VividId panel = vivid_node(ui, parent, n);
    const VividId side = VV_NODE(ui, panel, .rigid = true, .pad = {1, 0, 0, 0});
    vv_icon(ui, side, icon_of(p->about.severity), 14, c->severities[p->about.severity]);
    VividNode text = vv_line(t, p->about.message, t->text_size[1], t->text);
    text.wrap = true;
    text.max_width = MESSAGE;
    text.line_height = 1.4f;
    vivid_node(ui, panel, text);
}

static const char *plural(Vivid *ui, size_t n, const char *one) {
    return n ? vivid_format(ui, "%zu %s%s", n, one, n == 1 ? "" : "s") : NULL;
}

void vv_problem_strip(Vivid *ui, VividId parent, const VvCode *c) {
    if (!c->problem_count) return;
    const VividTheme *t = vivid_theme(ui);
    const size_t line = vivid_editor_line_at(c->editor, c->editor->selection.head);
    const VvProblem *worst = NULL;
    for (size_t i = vv_problem_from(c, line); i < c->problem_count && c->problems[i].about.line == line; ++i)
        if (!worst || c->problems[i].about.severity < worst->about.severity) worst = &c->problems[i];
    const char *text = worst && worst->about.message ? worst->about.message : NULL;
    size_t counts[4] = {0};
    VividSeverity severity = VV_SEVERITY_HINT;
    for (size_t i = 0; i < c->problem_count; ++i) {
        counts[c->problems[i].about.severity]++;
        if (c->problems[i].about.severity < severity) severity = c->problems[i].about.severity;
    }
    if (worst) severity = worst->about.severity;
    if (!text) {
        const char *errors = plural(ui, counts[0], "error"), *warnings = plural(ui, counts[1], "warning");
        const char *notes = plural(ui, counts[2] + counts[3], "note");
        text = vivid_format(ui, "%s%s%s%s%s", errors ? errors : "", errors && warnings ? ", " : "",
            warnings ? warnings : "", (errors || warnings) && notes ? ", " : "", notes ? notes : "");
    }
    const VividColor color = c->severities[severity];
    const VividId strip = VV_NODE(ui, parent, .flow = VV_ROW, .align = VV_CENTER, .gap = 6, .pad = {4, 10, 4,
        10}, .rigid = true, .borders = {1, 0, 0, 0}, .outline = t->border, .fill = vivid_alpha(color, 0.06f));
    vv_icon(ui, strip, icon_of(severity), 13, color);
    VividNode label = vv_line(t, text, fmaxf(11, c->size - 1), t->dimmed);
    label.ellipsis = true;
    label.grow = 1;
    vivid_node(ui, strip, label);
}
