#include "../kit.h"
#include <vivid/kit/nav.h>

typedef struct { bool ready, open; } State;

static State *state(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "nested"), sizeof(State), NULL);
}

static bool turn(Vivid *ui, const VividEvent *e, void *context) {
    const VvWire *w = context;
    State *s = state(ui, w->key);
    if (!s) return false;
    const bool plain = e->kind == VV_KEY_DOWN && !(e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER));
    const bool wants = e->kind == VV_PRESS || (plain && e->keyboard == (s->open ? VV_LEFT : VV_RIGHT));
    if (!wants) return false;
    s->open = !s->open;
    ui->dirty = true;
    vv_send(ui, w, (VividEvent){.kind = VV_CHANGE, .value = s->open});
    return true;
}

static void words(Vivid *ui, VividId row, const VividNavLink *p, VividColor ink, VividColor quiet) {
    const VividTheme *t = vivid_theme(ui);
    const VividId column = VV_NODE(ui, row, .width = VV_FLEX(1), .gap = 1);
    VividNode label = vv_line(t, p->label ? p->label : "", t->text_size[1], ink);
    label.weight = 500;
    label.ellipsis = true;
    vivid_node(ui, column, label);
    if (!p->note) return;
    VividNode note = vv_line(t, p->note, t->text_size[0], quiet);
    note.ellipsis = true;
    vivid_node(ui, column, note);
}

VividId vivid_navlink(Vivid *ui, VividId parent, VividNavLink p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : p.icon);
    const VvSurface lit = vv_surface(t, p.color, VV_LIGHT);
    const VividColor ink = p.active ? lit.ink : t->text;
    const bool over = !p.disabled && vivid_key_hovered(ui, key);
    State *s = p.nested ? state(ui, key) : NULL;
    if (s && !s->ready) *s = (State){true, p.open};
    VividNode n = {
        .role = p.nested ? VV_TREE_ITEM : VV_LINK, .label = p.label, .flow = VV_ROW, .align = VV_CENTER,
        .gap = 10, .pad = {8, 10, 8, 10}, .radius = vv_corner(t, VV_SCALE_AUTO), .checked = p.active,
        .ring = t->primary, .fill = p.active ? over ? lit.hover : lit.fill : over ? t->hover :
        (VividColor){0}, .fade = p.disabled ? 0.5f : 0,
    };
    VV_CONTROL(n, key, p);
    VividId outer = parent;
    if (s) {
        const VvWire wire = VV_WIRE(key, p);
        VividNode box = {.align = VV_STRETCH};
        VV_PLACE(box, p);
        box.tooltip = NULL;
        outer = vivid_node(ui, parent, box);
        n.handler = turn;
        n.context = vivid_copy(ui, &wire, sizeof(wire));
        n.tooltip = p.tooltip;
        if (!n.context) return VV_NONE;
    } else VV_PLACE(n, p);
    const VividId row = vivid_node(ui, outer, n);
    vv_icon(ui, row, p.icon, 18, p.active ? ink : t->dimmed);
    const VividColor tints[] = {vivid_mix(t->body, vivid_alpha(lit.hover, 1), lit.hover.a),
        vivid_mix(t->surface, vivid_alpha(lit.hover, 1), lit.hover.a)};
    words(ui, row, &p, ink, p.active ? vv_legible(t->dimmed, tints, 2) : t->dimmed);
    if (p.badge) {
        VividNode badge = vv_line(t, p.badge, t->text_size[0], ink);
        badge.weight = 600;
        const VividId pill = VV_NODE(ui, row, .pad = {1, 7, 1, 7}, .radius = 10, .rigid = true,
                                     .fill = p.active ? lit.hover : over ? t->border : t->hover);
        vivid_node(ui, pill, badge);
    }
    if (!s) return row;
    vv_icon(ui, row, s->open ? "chevron-down" : "chevron-right", 14, t->dimmed);
    if (!s->open) return VV_NONE;
    return VV_NODE(ui, outer, .align = VV_STRETCH, .pad = {0, 0, 0, p.icon ? 28 : 16});
}
