#include "../data.h"

size_t vv_drag_slot(const Vivid *ui, const VividKey *rows, size_t count, VividPoint at, bool across) {
    size_t slot = 0;
    for (size_t i = 0; i < count; ++i) {
        VividRect r;
        if (!vivid_rect(ui, rows[i], &r)) continue;
        const bool past = across ? at.x > r.x + r.w / 2 : at.y > r.y + r.h / 2;
        if (past) slot = i + 1;
    }
    return slot;
}

void vv_drag_mark(Vivid *ui, VividId parent, VividKey box, const VividKey *rows, size_t count, size_t slot,
                  bool across, float gap) {
    enum { THICK = 2 };
    VividRect in, r;
    if (!count || !vivid_rect(ui, box, &in) || !vivid_rect(ui, rows[slot < count ? slot : count - 1], &r))
        return;
    const float edge = across ? r.x - in.x + (slot < count ? 0 : r.w) : r.y - in.y + (slot < count ? 0 : r.h);
    const float middle = edge + (slot == 0 ? 0 : slot < count ? -gap / 2 : 0) - (slot ? THICK / 2.0f : 0);
    const float at = fmaxf(0, fminf(middle, (across ? in.w : in.h) - THICK));
    VividNode n = {.absolute = true, .fill = vivid_theme(ui)->primary, .radius = 1, .hit = VV_HIT_NONE};
    if (across) { n.x = at; n.y = r.y - in.y; n.width = THICK; n.height = r.h; }
    else { n.x = r.x - in.x; n.y = at; n.width = r.w; n.height = THICK; }
    vivid_node(ui, parent, n);
}

void vv_drag_chip(Vivid *ui, VividId parent, const char *label) {
    const VividTheme *t = vivid_theme(ui);
    const VividId chip = VV_NODE(ui, parent, .layer = VV_LAYER_NOTICE, .anchor = VV_AT_POINT,
        .x = ui->pointer.x + 12, .y = ui->pointer.y + 12, .pad = {5, 10, 5, 10},
        .radius = vv_corner(t, VV_SCALE_AUTO), .fill = t->surface, .border = 1, .outline = t->primary,
        .shadow = 12, .shadow_y = 3, .shade = VV_RGBA(0x000000, t->dark ? 0.45f : 0.16f),
        .hit = VV_HIT_NONE, .max_width = 260);
    VividNode text = vv_line(t, label && *label ? label : "\xE2\x80\xA6", t->text_size[1], t->text);
    text.ellipsis = true;
    vivid_node(ui, chip, text);
}

void vv_drag_scroll(Vivid *ui, VividId id, bool across) {
    enum { EDGE = 36, SPEED = 700 };
    double *last = vivid_state(ui, vivid_key("vvdragscroll"), sizeof(*last), NULL);
    if (!last) return;
    const float seconds = (float)fmin(fmax(ui->time - *last, 0), 0.05);
    *last = ui->time;
    for (; id && id <= ui->count; id = ui->nodes[id].parent) {
        const VividNode *d = &ui->nodes[id].desc;
        const VividKey key = ui->nodes[id].key;
        const bool sideways = d->flow == VV_ROW ? !d->scroll_across : d->scroll_across;
        VividRect r;
        if (d->role != VV_SCROLL || !d->keep_scroll || (!d->scroll_both && sideways != across) ||
                !vivid_rect(ui, key, &r)) continue;
        const float at = across ? ui->pointer.x - r.x : ui->pointer.y - r.y, size = across ? r.w : r.h;
        const float edge = fminf(EDGE, size / 4), near = fminf(at, size - at);
        VividPoint to = vivid_scroll_offset(ui, key);
        const VividPoint most = vivid_scroll_limit(ui, key);
        float *move = across ? &to.x : &to.y;
        const float limit = across ? most.x : most.y, from = *move;
        if (near > edge || near < -80) continue;
        const float speed = SPEED * (1 - fmaxf(near, 0) / edge) + 60;
        *move = vv_clamp(from + (at < size / 2 ? -speed : speed) * seconds, 0, limit);
        const bool room = at < size / 2 ? from > 0 : from < limit;
        if (!room) continue;
        if (*move != from) vivid_scroll_set(ui, key, to);
        vivid_animate(ui);
        return;
    }
}
