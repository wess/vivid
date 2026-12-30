#include "input.h"

typedef struct { VvWire wire; VvPicks picks; int64_t selected; } Choice;

static VvList *list(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "list"), sizeof(VvList), NULL);
}

static bool choose(Vivid *ui, const Choice *c, int64_t at) {
    VvList *l = list(ui, c->wire.key);
    if (l) l->open = false;
    ui->dirty = true;
    if (at < 0 || (size_t)at >= c->picks.count) return true;
    const VvPick *pick = &c->picks.shown[at];
    if (pick->disabled || pick->index == c->selected) return true;
    VvWire wire = c->wire;
    wire.index = pick->index;
    vv_send(ui, &wire, (VividEvent){.kind = VV_CHANGE, .text = pick->label, .value = (float)pick->index});
    return true;
}

static bool trigger(Vivid *ui, const VividEvent *e, void *context) {
    const Choice *c = context;
    VvList *l = list(ui, c->wire.key);
    const bool arrow = e->kind == VV_KEY_DOWN && (e->keyboard == VV_DOWN || e->keyboard == VV_UP);
    if (!l || (e->kind != VV_PRESS && !arrow)) return false;
    l->open = arrow || !l->open;
    l->at = c->selected;
    l->scroll = true;
    return true;
}

static bool pick(Vivid *ui, const VividEvent *e, void *context) {
    return e->kind == VV_PRESS && choose(ui, context, e->index);
}

static bool panel(Vivid *ui, const VividEvent *e, void *context) {
    const Choice *c = context;
    VvList *l = list(ui, c->wire.key);
    if (!l) return false;
    if (e->kind == VV_OUTSIDE && vivid_key_hovered(ui, c->wire.key)) return false;
    if (e->kind == VV_OUTSIDE || e->kind == VV_DISMISS) { l->open = false; return true; }
    if (vv_list_key(ui, l, e, c->picks.shown, c->picks.count, vv_pick_row) ||
            vv_popup_key(ui, l, e, &c->picks)) return true;
    if (e->kind != VV_KEY_DOWN) return e->kind == VV_PRESS;
    if (e->keyboard == VV_ENTER || e->keyboard == VV_SPACE) return choose(ui, c, l->at);
    if (e->keyboard == VV_TAB) l->open = false;
    return false;
}

static bool checked(const void *context, int64_t index) {
    return ((const Choice *)context)->selected == index;
}

VividId vivid_select(Vivid *ui, VividId parent, VividSelect p) {
    const VividTheme *t = vivid_theme(ui);
    const VvMetrics m = vv_metrics(p.size);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : p.placeholder);
    VvList *l = list(ui, key);
    if (!p.options) p.count = 0;
    const bool any = p.selected >= 0 && (size_t)p.selected < p.count;
    Choice *c = vivid_copy(ui, &(Choice){.wire = VV_WIRE(key, p), .selected = any ? p.selected : -1},
        sizeof(*c));
    if (!l || !c) return VV_NONE;
    if (p.disabled) l->open = false;
    if (l->open) c->picks = vv_picks(ui, p.options, p.count);
    VividNode box = {.fade = p.disabled ? 0.4f : 0, .disabled = p.disabled};
    VV_PLACE_INPUT(box, p);
    const VividId inner = vv_field(ui, parent, box, VV_FIELD_OF(p));
    VividNode n = vv_frame(t, l->open || vivid_key_focused(ui, key), p.error, p.size, p.radius);
    n.role = VV_COMBOBOX;
    n.label = VV_NAME(p);
    n.id = key;
    n.gap = 8;
    n.pad = (VividEdges){0, m.pad - 8, 0, m.pad - 6};
    n.focusable = n.no_ring = true;
    n.disabled = p.disabled;
    n.handler = trigger;
    n.context = c;
    const VividId frame = vivid_node(ui, inner, n);
    const char *icon = any && p.options[p.selected].icon ? p.options[p.selected].icon : p.icon;
    vv_icon(ui, frame, icon, m.text + 2, t->dimmed);
    VividNode label = vv_line(t, any ? p.options[p.selected].label : p.placeholder ? p.placeholder :
        "Pick one", m.text, any ? t->text : t->dimmed);
    label.width = VV_FLEX(1);
    label.ellipsis = true;
    vivid_node(ui, frame, label);
    vv_icon(ui, frame, "chevrons-up-down", m.text, t->dimmed);
    if (l->open)
        vv_popup(ui, inner, (VvPopup){.key = key, .anchor = key, .options = p.options, .picks = &c->picks,
            .list = l, .size = p.size, .trap = true, .empty = "No options", .checked = checked,
            .panel = panel, .pick = pick, .context = c});
    return inner;
}
