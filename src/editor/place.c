#include "view.h"

VividRect vv_view_inner(const Vivid *ui, VividId id) {
    const VvNode *n = &ui->nodes[id];
    const VividEdges pad = vv_padding(&n->desc);
    return (VividRect){n->rect.x + pad.left, n->rect.y + pad.top, fmaxf(0, n->rect.w - pad.left - pad.right),
                       fmaxf(0, n->rect.h - pad.top - pad.bottom)};
}

static float widest(Vivid *ui, VividId id, VvView *v) {
    const VividEditor *e = ui->nodes[id].desc.editor;
    /* The node can show another editor with the same revision. */
    const uint64_t of[] = {e->id, vv_view_dressed(ui, v) ? v->dress.version : 0};
    const uint64_t look = vv_hash(vv_hash(0, of, sizeof(of)), &ui->nodes[id].desc.font, sizeof(char *));
    const float row = vv_view_height(ui, id);
    if (v->wide_revision == e->revision && v->wide_look == look && v->wide_row == row) return v->wide;
    v->wide_look = look;
    v->wide_row = row;
    size_t most = 0;
    v->wide_line = 0;
    for (size_t i = 0; i < e->lines; ++i) {
        const size_t bytes = vivid_editor_line_end(e, i) - e->starts[i];
        if (bytes > most) { most = bytes; v->wide_line = i; }
    }
    VvShown r;
    v->wide = vv_view_row(ui, id, v->wide_line, -1, &r) ? r.text->width + r.look.left + r.look.right : 0;
    v->wide_revision = e->revision;
    return v->wide;
}

VividSize vv_editor_size(Vivid *ui, VividId id, float width) {
    const VividNode *d = &ui->nodes[id].desc;
    const VividEditor *e = d->editor;
    const float row = vv_view_height(ui, id);
    VvView *v = vv_view(ui, id);
    if (!v) return (VividSize){0, row};
    if (vv_view_wraps(ui, id) && width >= 0) return (VividSize){width, vv_view_top(ui, id, e->lines, width)};
    float w = widest(ui, id, v);
    if (!e->bytes && d->placeholder) {
        VividText style = vv_node_style(d);
        style.text = d->placeholder;
        style.wrap = false;
        const VvText *t = vv_text(ui, &style);
        if (t) w = t->natural;
    }
    return (VividSize){w + 2, vv_view_top(ui, id, e->lines, width)};
}

VividPoint vv_view_origin(Vivid *ui, VividId id) {
    const VividRect inner = vv_view_inner(ui, id);
    if (ui->nodes[id].desc.editor->options.multiline) return (VividPoint){inner.x, inner.y};
    const VvView *v = vv_view(ui, id);
    return (VividPoint){inner.x - (v ? v->scroll_x : 0), inner.y + (inner.h - vv_view_height(ui, id)) / 2};
}

void vv_view_each(Vivid *ui, VividId id, VividRect clip, VvEach each, void *context) {
    const VividEditor *e = ui->nodes[id].desc.editor;
    const VividRect inner = vv_view_inner(ui, id);
    const VividPoint at = vv_view_origin(ui, id);
    float top = 0;
    VvShown r;
    size_t line = e->options.multiline ? vv_view_line_at(ui, id, clip.y - at.y, inner.w, &top) : 0;
    for (; line < e->lines && at.y + top < clip.y + clip.h; ++line) {
        if (!vv_view_row(ui, id, line, inner.w, &r) || !each(ui, &r, (VividPoint){at.x, at.y + top}, context))
            return;
        top += r.height;
    }
}

static size_t at_point(Vivid *ui, VividId id, float x, float y) {
    const VividEditor *e = ui->nodes[id].desc.editor;
    const VividRect inner = vv_view_inner(ui, id);
    const VividPoint at = vv_view_origin(ui, id);
    float top;
    if (y < at.y && e->options.multiline) return 0;
    const size_t line = vv_view_line_at(ui, id, y - at.y, inner.w, &top);
    VvShown r;
    if (!vv_view_row(ui, id, line, inner.w, &r)) return vivid_editor_line_start(e, line);
    if (y - at.y - top >= r.height && e->options.multiline) return r.start + r.bytes;
    const VividPoint local = {x - at.x - r.look.left, y - at.y - top - r.look.above};
    return r.start + vv_row_source(&r, vv_text_at(ui, r.text, r.room, local));
}

size_t vv_view_at(Vivid *ui, VividId id, float x, float y) {
    const VvArenaMark mark = vv_mark(&ui->arena);
    const size_t at = at_point(ui, id, x, y);
    vv_rewind(&ui->arena, mark);
    return at;
}

static VividRect caret_at(Vivid *ui, VividId id, size_t offset) {
    const VividEditor *e = ui->nodes[id].desc.editor;
    const VividRect inner = vv_view_inner(ui, id);
    const VividPoint at = vv_view_origin(ui, id);
    const size_t line = vivid_editor_line_at(e, offset);
    VvShown r;
    if (!vv_view_row(ui, id, line, inner.w, &r)) return inner;
    const float top = vv_view_top(ui, id, line, inner.w);
    const VividRect c = vv_text_caret(ui, r.text, r.room, vv_row_shown(&r, offset - r.start));
    return (VividRect){at.x + r.look.left + c.x, at.y + top + r.look.above + c.y, 1, c.h};
}

VividRect vv_view_caret(Vivid *ui, VividId id, size_t offset) {
    const VvArenaMark mark = vv_mark(&ui->arena);
    const VividRect caret = caret_at(ui, id, offset);
    vv_rewind(&ui->arena, mark);
    return caret;
}

VividRect vv_editor_caret(Vivid *ui, VividId id) {
    return vv_view_caret(ui, id, ui->nodes[id].desc.editor->selection.head);
}

VividEditor *vv_editor_focused(Vivid *ui) {
    const VividId id = vv_lookup(ui, ui->focus);
    VividEditor *e = id ? ui->nodes[id].desc.editor : NULL;
    return e && !e->dead ? e : NULL;
}

static VividId shown(const Vivid *ui, VividKey key) {
    const VividId id = ui && ui->frame && !ui->building ? vv_lookup(ui, key) : 0;
    return id && ui->nodes[id].desc.editor ? id : 0;
}

bool vivid_editor_rect(Vivid *ui, VividKey key, size_t offset, VividRect *rect) {
    const VividId id = shown(ui, key);
    if (!id || !rect) return false;
    *rect = vv_view_caret(ui, id, vv_snap(ui->nodes[id].desc.editor, offset));
    return true;
}

size_t vivid_editor_at(Vivid *ui, VividKey key, VividPoint point) {
    const VividId id = shown(ui, key);
    return id && isfinite(point.x) && isfinite(point.y) ? vv_view_at(ui, id, point.x, point.y) : SIZE_MAX;
}
