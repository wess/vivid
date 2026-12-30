#include "hover.h"

#include <vivid/kit/overlay.h>

static VvHover *state(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "hover"), sizeof(VvHover), NULL);
}

static VvHover *shown(Vivid *ui, VividKey key) {
    VvHover *h = key ? state(ui, key) : NULL;
    return h && h->open && h->frame + 1 >= ui->frame ? h : NULL;
}

static bool hide(Vivid *ui, VividKey key) {
    VvHover *h = shown(ui, key);
    if (!h) return false;
    h->hidden = h->over;
    h->open = false;
    ui->dirty = true;
    return true;
}

bool vivid_hovercard_shown(Vivid *ui, const char *key) { return ui && key && shown(ui, vivid_key(key)); }

bool vivid_hovercard_hide(Vivid *ui, const char *key) {
    return ui && !ui->building && key && hide(ui, vivid_key(key));
}

static bool card(Vivid *ui, const VividEvent *e, void *context) {
    if (e->kind == VV_DISMISS) return hide(ui, *(const VividKey *)context);
    return e->kind == VV_PRESS || e->kind == VV_MENU;
}

VividId vivid_hovercard(Vivid *ui, VividId parent, VividHoverCard p) {
    const VividKey from = vv_hover_from(ui, parent, p.from);
    const VividKey key = p.id ? p.id : p.key ? vivid_key(p.key) : vivid_subkey(from, "hovercard");
    const VividKey panel = vivid_subkey(key, "panel");
    VvHover *h = from ? state(ui, key) : NULL;
    if (!h) return VV_NONE;
    if (p.disabled) *h = (VvHover){0};
    const bool focused = ui->focus_visible && (vivid_key_focused(ui, from) || vivid_focus_within(ui, panel));
    const bool over = !p.disabled && (vivid_key_hovered(ui, from) || vivid_key_hovered(ui, panel) || focused);
    if (!vv_hover(ui, h, over, vv_delay(p.open_delay, 0.3), vv_delay(p.close_delay, 0.15))) return VV_NONE;
    VividNode n = vv_panel(ui, parent, panel);
    n.anchor_to = from;
    n.anchor = p.placement;
    n.anchor_gap = 6;
    n.padding = vv_space(vivid_theme(ui), p.padding, VV_SM);
    n.min_width = p.width > 0 ? 0 : 180;
    n.max_width = 360;
    n.clip = true;
    n.handler = card;
    n.context = vivid_copy(ui, &key, sizeof(key));
    VV_PLACE(n, p);
    n.margin = (VividEdges){0};
    return vivid_node(ui, parent, n);
}
