#include "pane.h"

void vv_group_send(Vivid *ui, const VvGroup *g, VividEventKind kind, uint64_t index, VividEvent rest) {
    VvWire wire = g->wire;
    wire.index = rest.index = (int64_t)index;
    rest.kind = kind;
    vv_send(ui, &wire, rest);
}

static void refocus(Vivid *ui, const VvGroup *g, VividPane before) {
    ui->dirty = true;
    const VividPane now = vivid_panes_focused(g->panes);
    if (now != before) vv_group_send(ui, g, VV_FOCUS, now, (VividEvent){0});
}

static void select(Vivid *ui, const VvGroup *g, uint64_t item) {
    const VividPane before = vivid_panes_focused(g->panes);
    if (!vivid_panes_activate(g->panes, item)) return;
    vv_group_send(ui, g, VV_CHANGE, item, (VividEvent){0});
    refocus(ui, g, before);
}

static bool transfer(Vivid *ui, const VvGroup *g, uint64_t item, VividPane pane,
                     VividPaneSide side, size_t index) {
    const VividPane before = vivid_panes_focused(g->panes);
    if (!vivid_panes_move(g->panes, item, pane, side, index)) return false;
    vv_group_send(ui, g, VV_DRAG, item, (VividEvent){0});
    refocus(ui, g, before);
    return true;
}

static void dismiss(Vivid *ui, const VvPane *p, size_t at) {
    const VvGroup *g = p->group;
    const uint64_t item = p->items[at];
    if (!p->strip.closes || p->strip.items[at].fixed) return;
    const bool held = vivid_key_focused(ui, p->strip.tabs[at]);
    const VividKey tabs = g->tabs;
    VividPanes *panes = g->panes;
    vv_group_send(ui, g, VV_DISMISS, item, (VividEvent){.text = p->strip.items[at].label});
    uint64_t next;
    if (held && !vivid_panes_find(panes, item) && vivid_panes_active(panes, 0, &next))
        vivid_focus_key(ui, vivid_indexkey(tabs, next));
}

bool vv_pane_strip_event(Vivid *ui, const VividEvent *e, void *context) {
    const VvPane *p = context;
    if (e->index < 0 || (size_t)e->index >= p->strip.count) return false;
    if (e->kind == VV_CHANGE) select(ui, p->group, p->items[e->index]);
    else if (e->kind == VV_DISMISS) dismiss(ui, p, (size_t)e->index);
    return true;
}

static bool carried(Vivid *ui, const VvPane *p, size_t at, const VividEvent *e) {
    const unsigned held = e->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER);
    const VividKeyboardKey k = e->keyboard;
    const VividPaneSide side = k == VV_LEFT ? VV_PANE_LEFT : k == VV_RIGHT ? VV_PANE_RIGHT :
        k == VV_UP ? VV_PANE_UP : k == VV_DOWN ? VV_PANE_DOWN : VV_PANE_CENTER;
    if (!p->group->kind || side == VV_PANE_CENTER) return false;
    if (held == VV_ALT && (k == VV_LEFT || k == VV_RIGHT)) {
        const size_t to = k == VV_LEFT ? at - (at > 0) : at + 1;
        transfer(ui, p->group, p->items[at], p->name, VV_PANE_CENTER, to);
        return true;
    }
    if (held != (VV_ALT | VV_SHIFT)) return false;
    const VividPanes *panes = p->group->panes;
    const uint32_t from = vv_pane_cell(panes, p->name), to = from ? vv_pane_beside(panes, from, side) : 0;
    if (to) transfer(ui, p->group, p->items[at], vv_cell_of(panes, to)->name, VV_PANE_CENTER, SIZE_MAX);
    else transfer(ui, p->group, p->items[at], p->name, side, 0);
    return true;
}

static bool torn(Vivid *ui, const VvPane *p, size_t at, const VividEvent *e) {
    static const float near = 24, lost = 1e5f;
    const VvGroup *g = p->group;
    VividRect r;
    if (!g->tears || !g->kind || e->button != VV_PRIMARY || !vivid_rect(ui, g->wire.key, &r)) return false;
    const float out = fmaxf(fmaxf(r.x - e->x, e->x - r.x - r.w), fmaxf(r.y - e->y, e->y - r.y - r.h));
    if (out < near || out > lost || (e->x == -1 && e->y == -1)) return false;
    if (vivid_panes_count(g->panes) == 1 && p->strip.count == 1) return false;
    const VividPane before = vivid_panes_focused(g->panes);
    if (!vivid_panes_close(g->panes, p->items[at])) return false;
    vv_group_send(ui, g, VV_DROP, p->items[at], (VividEvent){.x = e->x, .y = e->y,
        .text = p->strip.items[at].label});
    refocus(ui, g, before);
    return true;
}

bool vv_pane_tab_event(Vivid *ui, const VividEvent *e, void *context) {
    const VvPane *p = context;
    if (e->index < 0 || (size_t)e->index >= p->strip.count) return false;
    const size_t at = (size_t)e->index;
    if (e->kind == VV_POINTER_DOWN && e->button == VV_MIDDLE) { dismiss(ui, p, at); return true; }
    if (e->kind == VV_POINTER_UP) return torn(ui, p, at, e);
    if (e->kind == VV_KEY_DOWN && carried(ui, p, at, e)) return true;
    if (e->kind != VV_MENU) return vv_tabs_event(ui, e, (void *)(uintptr_t)&p->strip);
    select(ui, p->group, p->items[at]);
    vv_group_send(ui, p->group, VV_MENU, p->items[at], (VividEvent){.x = e->x, .y = e->y,
        .text = p->strip.items[at].label});
    return true;
}

bool vv_group_dragged(const VvGroup *g, VividKey source, uint64_t *item) {
    for (size_t i = 0; source && i < g->panes->count; ++i) {
        const VvCell *c = &g->panes->cells[i];
        for (size_t at = 0; at < c->count; ++at) {
            if (vivid_indexkey(g->tabs, c->items[at]) != source) continue;
            *item = c->items[at];
            return true;
        }
    }
    return false;
}

bool vv_pane_bar_event(Vivid *ui, const VividEvent *e, void *context) {
    const VvPane *p = context;
    uint64_t item;
    if (e->kind != VV_DROP || !vv_group_dragged(p->group, e->source, &item)) return e->kind == VV_DRAG_OVER;
    size_t to = vv_drag_slot(ui, p->strip.tabs, p->strip.count, (VividPoint){e->x, e->y}, true);
    for (size_t i = 0; i < to; ++i) if (p->items[i] == item) { to--; break; }
    transfer(ui, p->group, item, p->name, VV_PANE_CENTER, to);
    return true;
}

bool vv_pane_body_event(Vivid *ui, const VividEvent *e, void *context) {
    const VvPane *p = context;
    uint64_t item;
    VividRect r;
    if (e->kind != VV_DROP || !vv_group_dragged(p->group, e->source, &item) || !vivid_rect(ui, e->key, &r))
        return e->kind == VV_DRAG_OVER;
    const VividPaneSide side = vv_drop_side(r, (VividPoint){e->x, e->y});
    if (side != VV_PANE_CENTER || vivid_panes_find(p->group->panes, item) != p->name)
        transfer(ui, p->group, item, p->name, side, SIZE_MAX);
    return true;
}

bool vv_pane_event(Vivid *ui, const VividEvent *e, void *context) {
    const VvPane *p = context;
    if (e->kind != VV_POINTER_DOWN && !(e->kind == VV_FOCUS && e->value > 0)) return false;
    const VividPane before = vivid_panes_focused(p->group->panes);
    if (!p->group->wire.disabled && vivid_panes_focus(p->group->panes, p->name))
        refocus(ui, p->group, before);
    return false;
}
