#include "../kit.h"
#include <vivid/kit/overlay.h>

typedef struct { VvWire wire; uint64_t frame; bool open, controlled; } Popover;

static Popover *state(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "popover"), sizeof(Popover), NULL);
}

static bool usable(const Vivid *ui, const Popover *s) {
    return s->frame && s->frame == ui->frame && !s->wire.disabled;
}

static bool turn(Vivid *ui, Popover *s, bool open) {
    if (!usable(ui, s) || s->open == open) return false;
    if (!s->controlled) s->open = open;
    ui->dirty = true;
    const VvWire wire = s->wire;
    vv_send(ui, &wire, (VividEvent){.kind = VV_CHANGE, .value = open});
    return true;
}

bool vivid_popover_show(Vivid *ui, const char *key, bool open) {
    Popover *s = ui && !ui->building && key && *key ? state(ui, vivid_key(key)) : NULL;
    if (!s || !usable(ui, s) || s->controlled) return false;
    s->open = open;
    ui->dirty = true;
    return true;
}

bool vivid_popover_shown(Vivid *ui, const char *key) {
    const Popover *s = ui && key && *key ? state(ui, vivid_key(key)) : NULL;
    return s && s->open;
}

static bool press(Vivid *ui, const VividEvent *e, VividKey key) {
    Popover *s = state(ui, key);
    const bool arrow = e->kind == VV_KEY_DOWN && e->keyboard == VV_DOWN;
    return s && (e->kind == VV_PRESS || arrow) && turn(ui, s, arrow || !s->open);
}

bool vivid_popover_toggle(Vivid *ui, const VividEvent *e, void *key) {
    return ui && e && key && press(ui, e, vivid_key(key));
}

static bool button(Vivid *ui, const VividEvent *e, void *key) { return press(ui, e, *(const VividKey *)key); }

typedef struct { VividKey key, from; } Panel;

static bool panel(Vivid *ui, const VividEvent *e, void *context) {
    const Panel *p = context;
    Popover *s = state(ui, p->key);
    if (!s) return false;
    if (e->kind == VV_OUTSIDE) return !vivid_key_hovered(ui, p->from) && turn(ui, s, false);
    if (e->kind == VV_DISMISS) return turn(ui, s, false);
    return e->kind == VV_PRESS || e->kind == VV_MENU;
}

VividId vivid_popover(Vivid *ui, VividId parent, VividPopover p) {
    const bool own = p.label || p.icon;
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : p.icon ? p.icon : p.from);
    Popover *s = key ? state(ui, key) : NULL;
    if (!s) return VV_NONE;
    s->wire = VV_WIRE(key, p);
    if (p.controlled || !s->frame || s->frame + 1 < ui->frame) s->open = p.open;
    if (p.disabled) s->open = false;
    s->controlled = p.controlled;
    s->frame = ui->frame;
    const Panel made = {key, own ? key : vivid_key(p.from)};
    VividKey *held = vivid_copy(ui, &key, sizeof(key));
    if (own && p.label)
        vivid_pushbutton(ui, parent, (VividPushButton){.label = p.label, .icon = p.icon, .id = key,
            .trailing = "chevron-down", .variant = p.variant ? p.variant : VV_NEUTRAL, .color = p.color,
            .size = p.size, .radius = p.radius, .disabled = p.disabled, .on = button, .context = held,
            .margin = p.margin, .self = p.self, .grow = p.grow, .rigid = p.rigid, .tab_index = p.tab_index,
            .tooltip = s->open ? NULL : p.tooltip});
    else if (own)
        vivid_actionicon(ui, parent, (VividActionIcon){.icon = p.icon, .id = key, .label = p.tooltip,
            .variant = p.variant ? p.variant : VV_NEUTRAL, .color = p.color, .size = p.size ? p.size : VV_LG,
            .radius = p.radius, .disabled = p.disabled, .on = button, .context = held, .margin = p.margin,
            .self = p.self, .tab_index = p.tab_index});
    if (!s->open) return VV_NONE;
    VividNode n = vv_panel(ui, parent, vivid_subkey(key, "panel"));
    n.role = VV_DIALOG;
    n.label = p.label;
    n.anchor_to = made.from;
    n.anchor = p.placement;
    n.anchor_gap = 6;
    n.min_width = p.width > 0 ? 0 : 180;
    n.trap = true;
    n.tab_index = 0;
    n.handler = panel;
    n.context = vivid_copy(ui, &made, sizeof(made));
    if (p.width > 0) n.width = p.width;
    if (p.height > 0) n.height = p.height;
    if (p.min_width > 0) n.min_width = p.min_width;
    if (p.max_width > 0) n.max_width = p.max_width;
    if (p.min_height > 0) n.min_height = p.min_height;
    if (p.max_height > 0) n.max_height = p.max_height;
    const VividId id = vivid_node(ui, parent, n);
    return VV_NODE(ui, id, .role = VV_SCROLL, .id = vivid_subkey(key, "body"), .keep_scroll = true,
        .align = VV_STRETCH, .padding = vv_space(vivid_theme(ui), p.padding, VV_SM), .gap = 8,
        .height = p.height > 0 ? VV_FILL : 0);
}
