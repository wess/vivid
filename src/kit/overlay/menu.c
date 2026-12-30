#include "items.h"

typedef struct { VvWire wire; const VividMenuItem *items; size_t count; } Trigger;

static bool trigger(Vivid *ui, const VividEvent *e, void *context) {
    const Trigger *t = context;
    VvMenuState *s = vv_menu_state(ui, t->wire.key);
    const bool arrow = e->kind == VV_KEY_DOWN && e->keyboard == VV_DOWN;
    if (!s || (e->kind != VV_PRESS && !arrow)) return false;
    if (s->open) { s->open = false; return true; }
    vv_menu_open(s);
    if (arrow || ui->focus_visible) vv_menu_first(s, t->items, t->count);
    return true;
}

VividId vivid_menu(Vivid *ui, VividId parent, VividMenu p) {
    p.items = vv_items(ui, p.items, &p.count, VV_MENU_DEPTH);
    const VvWire made = VV_WIRE(VV_KEYED(ui, parent, p, p.label ? p.label : p.icon), p);
    Trigger *t = vivid_copy(ui, &(Trigger){made, p.items, p.count}, sizeof(*t));
    VvMenuState *s = vv_menu_state(ui, made.key);
    if (!t || !s) return VV_NONE;
    if (p.disabled) s->open = false;
    VividPushButton b = {
        .id = made.key, .label = p.label, .icon = p.icon, .trailing = "chevron-down",
        .variant = p.variant ? p.variant : VV_NEUTRAL, .color = p.color, .size = p.size, .radius = p.radius,
        .disabled = p.disabled, .on = trigger, .context = t, .width = p.width, .height = p.height,
        .min_width = p.min_width, .max_width = p.max_width, .min_height = p.min_height,
        .max_height = p.max_height, .grow = p.grow, .margin = p.margin, .self = p.self, .rigid = p.rigid,
        .tab_index = p.tab_index, .tooltip = s->open ? NULL : p.tooltip,
    };
    const VividId id = vivid_pushbutton(ui, parent, b);
    vv_menu_panels(ui, parent, s, (VvMenuPanel){.wire = made, .items = p.items, .count = p.count,
        .size = p.size, .anchor_to = made.key, .gap = 4});
    return id;
}
