#include "../kit.h"
#include <vivid/kit/nav.h>

VividId vivid_statusbar(Vivid *ui, VividId parent, VividStatusBar p) {
    const VividTheme *t = vivid_theme(ui);
    VividNode n = {.flow = VV_ROW, .align = VV_CENTER, .width = VV_FILL, .height = 28, .rigid = true,
        .pad = {0, 12, 0, 12}, .gap = 12, .fill = t->surface, .outline = t->border, .borders = {!p.top, 0,
        p.top, 0}, .clip = true};
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.tooltip);
    VV_PLACE(n, p);
    return vivid_node(ui, parent, n);
}

VividId vivid_statusgroup(Vivid *ui, VividId parent, VividStatusGroup p) {
    VividNode n = {.flow = VV_ROW, .align = VV_CENTER, .gap = 12, .grow = p.side != VV_STATUS_CENTER,
        .clip = true, .height = VV_FILL, .justify = p.side == VV_STATUS_RIGHT ? VV_ALIGN_END : VV_START};
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.tooltip);
    VV_PLACE(n, p);
    return vivid_node(ui, parent, n);
}

VividId vivid_statusitem(Vivid *ui, VividId parent, VividStatusItem p) {
    const VividTheme *t = vivid_theme(ui);
    const bool live = p.action || p.on;
    const VividKey key = live || p.key || p.id ||
        p.tooltip ? VV_KEYED(ui, parent, p, p.label ? p.label : p.tooltip ? p.tooltip : p.icon) : 0;
    const VividColor ink = vv_unset(p.color) ? t->dimmed : vv_ink(t, p.color);
    VividNode n = {.flow = VV_ROW, .align = VV_CENTER, .gap = 5, .label = p.label ? p.label : p.tooltip,
        .id = key, .fade = p.disabled ? 0.5f : 0};
    if (live) {
        VV_CONTROL(n, key, p);
        n.role = VV_BUTTON;
        n.height = 20;
        n.pad = (VividEdges){0, 6, 0, 6};
        n.radius = 4;
        n.ring = t->primary;
        if (!p.disabled && vivid_key_hovered(ui, key)) n.fill = t->hover;
    }
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    vv_icon(ui, id, p.icon, 14, ink);
    if (p.label) {
        VividNode text = vv_line(t, p.label, t->text_size[0], ink);
        text.ellipsis = true;
        vivid_node(ui, id, text);
    }
    return id;
}
