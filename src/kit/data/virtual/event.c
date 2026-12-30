#include "../data.h"

static bool roll_key(Vivid *ui, const VvWire *w, VvRollState *s, const VividEvent *e) {
    if (e->kind != VV_KEY_DOWN || (e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER | VV_SHIFT))) return false;
    const double page = s->view * 0.9;
    switch (e->keyboard) {
        case VV_UP: return vv_roll_to(ui, w, s, s->offset - 40);
        case VV_DOWN: return vv_roll_to(ui, w, s, s->offset + 40);
        case VV_PAGE_UP: return vv_roll_to(ui, w, s, s->offset - page);
        case VV_PAGE_DOWN: return vv_roll_to(ui, w, s, s->offset + page);
        case VV_HOME: return vv_roll_to(ui, w, s, 0);
        case VV_END: return vv_roll_to(ui, w, s, INFINITY);
        default: return false;
    }
}

static void across(Vivid *ui, VividId id, float dx) {
    for (id = id ? ui->nodes[id].parent : 0; id && dx != 0; id = ui->nodes[id].parent) {
        const VvNode *n = &ui->nodes[id];
        if (n->desc.role != VV_SCROLL || !n->desc.keep_scroll || n->limit_x <= 0) continue;
        vivid_scroll_set(ui, n->key, (VividPoint){vv_clamp(n->scroll_x + dx, 0, n->limit_x), n->scroll_y});
        return;
    }
}

static void focus(Vivid *ui, const VvWire *w, VvRollState *s, const VividEvent *e) {
    const VividId view = vv_lookup(ui, e->key), target = vv_lookup(ui, e->target);
    VividId row = target;
    if (!view || !target || view == target) return;
    while (row && ui->nodes[ui->nodes[row].parent].parent != view) row = ui->nodes[row].parent;
    s->held = row && e->value > 0;
    if (!s->held) return;
    s->hold = (size_t)ui->nodes[row].desc.index;
    s->hold_key = ui->nodes[row].key;
    if (!ui->focus_visible) return;
    const VividRect at = ui->nodes[target].rect, in = ui->nodes[view].rect;
    const float below = at.y + at.h - in.y - in.h;
    if (at.y < in.y || at.h > in.h) vv_roll_to(ui, w, s, s->offset + at.y - in.y);
    else if (below > 0) vv_roll_to(ui, w, s, s->offset + below);
}

bool vv_roll_event(Vivid *ui, const VividEvent *e, void *context) {
    const VvWire *w = context;
    VvRollState *s = vv_roll_state(ui, w->key);
    if (!s) return false;
    switch (e->kind) {
        case VV_WHEEL:
            if (e->dy == 0 || !vv_roll_to(ui, w, s, s->offset + e->dy)) return false;
            across(ui, vv_lookup(ui, e->key), e->dx);
            return true;
        case VV_FOCUS: focus(ui, w, s, e); return false;
        case VV_KEY_DOWN: return roll_key(ui, w, s, e);
        default: return false;
    }
}

void vivid_virtuallist_show(Vivid *ui, VividKey key, size_t index, VividShow how) {
    vv_roll_show(ui, key, index, how);
    VvRollState *s = ui && key ? vv_roll_state(ui, key) : NULL;
    if (s) s->goal.data = true;
}

VividListView vivid_virtuallist_view(Vivid *ui, VividKey key) {
    const VvRollState *s = ui && key ? vv_roll_state(ui, key) : NULL;
    if (!s) return (VividListView){0};
    return (VividListView){.first = s->first, .count = s->shown, .offset = fmax(0, s->offset),
        .limit = s->limit, .end = s->begun && s->offset >= s->limit - 1};
}
