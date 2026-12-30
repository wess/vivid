#include "row.h"
#include "writer.h"

static void dress(Vivid *ui, const VvWriter *w, const VividMarkdownRow *row, VvLook *look) {
    static const VvPart none = {0};
    const bool done = row->line.task && row->line.checked && row->source_bytes <= VV_LONG_LINE;
    VvPart *parts = vv_alloc(&ui->arena, (row->part_count + 1) * sizeof(*parts));
    VividSpan *spans = vv_alloc(&ui->arena, (row->run_count + 1) * sizeof(*spans));
    if (!parts || !spans) return;
    for (unsigned i = 0; i < row->part_count; ++i) {
        const VividMarkdownPart *p = &row->parts[i];
        parts[i] = (VvPart){p->source, p->shown, p->source_bytes, p->shown_bytes};
    }
    for (unsigned i = 0; i < row->run_count; ++i) {
        const VvRun *run = &row->runs[i];
        if (!run->flags && !done) continue;
        VividSpan span = vv_mark_span(&w->style, run, run->start, run->end);
        if (run->flags & (VV_IS_SYNTAX | VV_IS_BREAK))
            span = (VividSpan){.start = run->start, .end = run->end, .ink = w->style.dimmed,
                .bold = span.bold, .italic = span.italic, .font = span.font};
        else if (done && span.ink.a <= 0) span.ink = w->style.dimmed;
        spans[look->span_count++] = span;
    }
    look->text = row->text;
    look->parts = row->part_count ? parts : &none;
    look->part_count = row->part_count ? row->part_count : 1;
    look->spans = spans;
}

VvWritten vv_writer_line(const VvWriter *w, size_t line) {
    const VividEditor *e = w->editor;
    const size_t start_at = vivid_editor_line_start(e, line),
        bytes = vivid_editor_line_end(e, line) - start_at;
    VvMarkScan scan = vv_states_at(&w->states, line).mark;
    const char *text = e->text + start_at;
    return (VvWritten){vv_mark_line(text, bytes, &scan), text,
        (uint32_t)(bytes < UINT32_MAX / 2 ? bytes : UINT32_MAX / 2)};
}

void vv_writer_look(Vivid *ui, const VividEditor *e, size_t line, bool measure, VvLook *look, void *context) {
    const VvWriter *w = context;
    const VvWritten l = vv_writer_line(w, line);
    const VvMarkLine *is = &l.is;
    const float em = w->style.em;
    const bool shows = vv_writer_shows(w, line), item = vv_written_item(is);
    (void)e;
    VividMarkdownRow row;
    const bool built = is->kind != VV_LINE_CODE && vv_mark_show(&ui->arena, l.text, l.bytes, is, shows, &row);
    if (!built) vv_mark_sizes(is, &row);
    look->size = em * row.size;
    look->line_height = row.line_height;
    look->above = em * row.above;
    look->below = em * row.below;
    if (vv_written_code(is)) look->left = look->right = em * 0.75f;
    if (vv_written_code(is) || is->kind == VV_LINE_FRONT || is->kind == VV_LINE_TABLE)
        look->font = w->style.mono;
    else {
        look->weight = is->kind == VV_LINE_HEADING ? 700 : 0;
        if (is->quotes && (item || !shows)) look->left = (float)is->quotes * em * 1.1f;
        if (item)
            look->left += (float)(is->indent < 60 ? is->indent : 60) * em * 0.5f +
                (is->task || is->kind == VV_LINE_BULLET ? roundf(em * 1.6f) : vv_mark_number(is->number, em) +
                em * 0.4f);
    }
    if (built) dress(ui, w, &row, look);
    else if (is->kind == VV_LINE_CODE)
        vv_code_line(ui, look, l.text, l.bytes, w->tab, VV_LANGUAGE_MARKDOWN,
            vv_states_at(&w->states, line), w->colors, measure);
}
