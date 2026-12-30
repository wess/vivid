#include "writer.h"

typedef struct { const VvWriter *w; VividRect inner; } Under;

static VividRect writer_box(const VvWriter *w, const VvLook *look) {
    const float em = w->style.em, side = roundf(em * 1.05f), line = look->size * look->line_height;
    return (VividRect){look->left - side - roundf(em * 0.45f),
        look->above + roundf((line - side) / 2), side, side};
}

static void marker(Vivid *ui, const VvWriter *w, const VvMarkLine *l, const VvLook *look, VividPoint at) {
    const float em = w->style.em, line = look->size * look->line_height;
    if (l->task) {
        VividRect box = writer_box(w, look);
        box.x += at.x;
        box.y += at.y;
        vv_mark_box(ui, box, l->checked, &w->style);
        return;
    }
    if (l->kind == VV_LINE_BULLET) {
        vv_mark_bullet(ui, (VividPoint){at.x + look->left - roundf(em * 0.75f),
            at.y + look->above + line / 2}, &w->style);
        return;
    }
    char number[16];
    snprintf(number, sizeof(number), "%u%c", l->number, l->mark);
    const VividText text = {.text = number, .font = w->style.font, .size = em,
        .line_height = line / em, .align = VV_TEXT_END};
    const float width = vv_mark_number(l->number, em);
    vivid_draw_text(ui, (VividPoint){at.x + look->left - em * 0.4f - width, at.y + look->above}, &text,
        width, w->style.dimmed);
}

static bool row(Vivid *ui, const VvShown *r, VividPoint at, void *context) {
    const Under *u = context;
    const VvWriter *w = u->w;
    const VvWritten l = vv_writer_line(w, r->line);
    const VvMarkLine *is = &l.is;
    const float em = w->style.em;
    const bool item = vv_written_item(is), shows = vv_writer_shows(w, r->line);
    if (vv_written_code(is)) {
        const float round = vv_corner(vivid_theme(ui), VV_SCALE_AUTO), top = is->fence ? round : 0,
            bottom = is->fence || is->kind == VV_LINE_CODE ? 0 : round;
        vivid_draw_quad(ui, (VividQuad){.rect = {at.x, at.y, u->inner.w, r->height}, .fill = w->style.code,
            .corners = {top, top, bottom, bottom}});
        return true;
    }
    if (is->kind == VV_LINE_FRONT || is->kind == VV_LINE_TABLE) return true;
    for (unsigned i = 0; i < is->quotes && (item || !shows); ++i)
        vivid_draw_rect(ui, (VividRect){at.x + (float)i * em * 1.1f + 1, at.y, 3, r->height}, w->quote, 0);
    if (item) marker(ui, w, is, &r->look, at);
    if (is->kind == VV_LINE_RULE && !shows)
        vivid_draw_rect(ui, (VividRect){at.x + r->look.left, at.y + floorf(r->height / 2) - 1,
            u->inner.w - r->look.left, 1}, w->style.border, 0);
    return true;
}

void vv_writer_under(Vivid *ui, VividRect bounds, void *context) {
    const VvWriter *w = context;
    const VividId id = vv_lookup(ui, w->key);
    (void)bounds;
    if (!id || !ui->nodes[id].desc.editor) return;
    Under u = {w, vv_view_inner(ui, id)};
    vv_view_each(ui, id, vv_paint_clip(ui), row, &u);
}

static bool at_point(Vivid *ui, const VvWriter *w, float x, float y, VvAt *place) {
    const VividId id = vv_lookup(ui, w->key);
    if (!id || !ui->nodes[id].desc.editor) return false;
    const VividPoint origin = vv_view_origin(ui, id);
    const float width = vv_view_inner(ui, id).w;
    float top;
    const size_t line = vv_view_line_at(ui, id, y - origin.y, width, &top);
    VvShown r;
    if (!vv_view_row(ui, id, line, width, &r)) return false;
    *place = (VvAt){.line = line, .offset = vv_view_at(ui, id, x, y)};
    x -= origin.x;
    y -= origin.y + top;
    if (y < 0 || y > r.height) return false;
    const VvWritten l = vv_writer_line(w, line);
    const VvMarkLine *is = &l.is;
    if (is->task)
        place->box = x >= writer_box(w, &r.look).x - 4 && x < r.look.left && y >= r.look.above &&
            y <= r.look.above + r.look.size * r.look.line_height;
    const float right = r.look.left + r.text->width;
    if (is->end <= is->content || l.bytes > VV_LONG_LINE || vv_written_code(is) ||
            is->kind == VV_LINE_FRONT || is->kind == VV_LINE_TABLE || x < r.look.left || x > right)
        return true;
    const VvInline in = vv_mark_inline(&ui->arena, l.text + is->content, is->end - is->content);
    for (unsigned i = 0; i < in.link_count; ++i) {
        const size_t from = r.start + is->content + in.links[i].start,
            to = r.start + is->content + in.links[i].end;
        if (place->offset >= from && place->offset < to) { place->link = i + 1; break; }
    }
    return true;
}

bool vv_writer_at(Vivid *ui, const VvWriter *w, float x, float y, VvAt *place) {
    const VvArenaMark mark = vv_mark(&ui->arena);
    const bool found = at_point(ui, w, x, y, place);
    vv_rewind(&ui->arena, mark);
    return found;
}

bool vv_writer_open(Vivid *ui, const VvWriter *w, const VvAt *place) {
    const VvWritten l = vv_writer_line(w, place->line);
    if (!place->link) return false;
    const char *text = l.text + l.is.content;
    const VvInline in = vv_mark_inline(&ui->arena, text, l.is.end - l.is.content);
    if (place->link > in.link_count) return false;
    char *target = vv_mark_target(&ui->arena, text, &in.links[place->link - 1]);
    return target && (vv_send(ui, &w->wire, (VividEvent){.kind = VV_URL, .text = target}), true);
}
