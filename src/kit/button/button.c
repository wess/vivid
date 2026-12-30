#include "target.h"

static VividColor fill(const Vivid *ui, VividKey key, const VvSurface *s, bool inert) {
    return !inert && vivid_key_hovered(ui, key) ? s->hover : s->fill;
}

VividId vivid_pushbutton(Vivid *ui, VividId parent, VividPushButton p) {
    const VividTheme *t = vivid_theme(ui);
    const VvSurface s = vv_surface(t, p.color, p.variant ? p.variant : VV_FILLED);
    const VvMetrics m = vv_metrics(p.size);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : p.icon);
    const bool inert = p.disabled || p.loading;
    VividNode n = {
        .role = VV_BUTTON, .label = p.label, .flow = VV_ROW, .align = VV_CENTER, .justify = VV_CENTER,
        .gap = 8, .height = m.height, .pad = {0, m.pad, 0, m.pad}, .radius = vv_corner(t, p.radius),
        .rigid = true, .fill = fill(ui, key, &s, inert), .outline = s.border, .border = s.border.a > 0,
        .ring = t->primary, .fade = p.disabled ? 0.4f : 0, .autofocus = p.autofocus,
    };
    if (p.full) { n.width = VV_FILL; n.rigid = false; }
    VV_CONTROL(n, key, p);
    n.disabled = inert;
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    if (p.loading) vv_spinner(ui, id, key, m.text, s.ink);
    else vv_icon(ui, id, p.icon, m.text + 2, s.ink);
    if (p.label) {
        VividNode text = vv_line(t, p.label, m.text, s.ink);
        text.weight = 600;
        text.ellipsis = true;
        vivid_node(ui, id, text);
    }
    vv_icon(ui, id, p.trailing, m.text + 2, s.ink);
    vv_button_ink(ui, id, s.ink);
    return id;
}

VividId vivid_actionicon(Vivid *ui, VividId parent, VividActionIcon p) {
    const VividTheme *t = vivid_theme(ui);
    const VividVariant variant = p.variant ? p.variant : p.selected ? VV_LIGHT : VV_SUBTLE;
    const VvSurface s = vv_surface(t, vv_unset(p.color) && !p.selected ? VV_GRAY : p.color, variant);
    const float side = vv_square(p.size, VV_MD), target = fmaxf(side, VV_TARGET);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : p.icon);
    const bool inert = p.disabled || p.loading;
    if (!p.tooltip) p.tooltip = p.label;
    VividNode n = {
        .role = VV_BUTTON, .label = p.label ? p.label : p.icon, .align = VV_CENTER, .justify = VV_CENTER,
        .width = target, .height = target, .rigid = true, .radius = vv_corner(t, p.radius),
        .fill = fill(ui, key, &s, inert), .outline = s.border, .border = s.border.a > 0, .ring = t->primary,
        .fade = p.disabled ? 0.5f : 0, .checked = p.selected,
    };
    VV_CONTROL(n, key, p);
    n.disabled = inert;
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    const VividId face = side < target ? vv_inset(ui, id, p.width != 0 ? VV_FILL : side,
        p.height != 0 ? VV_FILL : side) : id;
    if (p.loading) vv_spinner(ui, face, key, floorf(side / 2), s.ink);
    else vv_icon(ui, face, p.icon, floorf(side / 2) + (side < 30 ? 2 : 0), s.ink);
    vv_button_ink(ui, id, s.ink);
    return id;
}
