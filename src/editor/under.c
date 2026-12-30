#include "view.h"

size_t vv_editor_under(Vivid *ui, VividPoint p) {
    const VividEditor *e = vv_editor_focused(ui);
    const VividId id = e && ui->frame && !ui->building && !vv_editor_secret(e) ? vv_lookup(ui, ui->focus) : 0;
    if (!id || !vv_inside(ui->nodes[id].clip, p.x, p.y)) return SIZE_MAX;
    size_t at = vv_view_at(ui, id, p.x, p.y);
    VividRect caret = vv_view_caret(ui, id, at);
    for (unsigned i = 0; i < 32 && at && caret.x > p.x; ++i) {
        const size_t before = vv_snap(e, at - 1);
        const VividRect next = vv_view_caret(ui, id, before);
        if (next.y != caret.y) break;
        at = before;
        caret = next;
    }
    return at;
}
