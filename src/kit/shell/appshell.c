#include "../surface/surface.h"
#include <vivid/kit/shell.h>

VividId vivid_appshell(Vivid *ui, VividId parent, VividAppShell p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "shell");
    VividNode n = {.id = key, .width = VV_FILL, .height = VV_FILL, .align = VV_STRETCH,
        .fill = vv_or(p.fill, t->body)};
    VV_PLACE(n, p);
    const VividId root = vivid_node(ui, parent, n);
    VV_NODE(ui, root, .id = vivid_subkey(key, "header"), .rigid = true);
    const VividId middle = VV_NODE(ui, root, .flow = VV_ROW, .height = VV_FILL, .align = VV_STRETCH);
    VV_NODE(ui, root, .id = vivid_subkey(key, "footer"), .rigid = true);
    VV_NODE(ui, middle, .id = vivid_subkey(key, "navbar"), .rigid = true);
    const VividId main = VV_NODE(ui, middle, .id = vivid_subkey(key, "main"), .label = p.label,
        .role = p.fixed ? VV_GROUP : VV_SCROLL, .keep_scroll = !p.fixed, .clip = p.fixed, .width = VV_FILL,
        .align = VV_STRETCH, .padding = p.padding ? vv_space(t, p.padding, VV_MD) : 0,
        .gap = p.gap ? vv_space(t, p.gap, VV_MD) : 0);
    VV_NODE(ui, middle, .id = vivid_subkey(key, "aside"), .rigid = true);
    return main;
}

typedef struct { const char *name; float size; bool row; VividEdges line; VividPoint away; } Side;

static VividId part(Vivid *ui, VividId parent, VividShellPart p, Side s) {
    const VividTheme *t = vivid_theme(ui);
    const VividId id = vv_slot(ui, parent, s.name);
    if (!id) return VV_NONE;
    const float asked = s.row ? p.height : p.width, size = asked > 0 ? asked : s.size;
    const float shown = vv_clamp(vivid_tween(ui, vivid_subkey(ui->nodes[id].key, "open"), !p.closed,
        0.18f, VV_EASE_OUT), 0, 1);
    if (shown <= 0) return VV_NONE;
    VividNode *slot = &ui->nodes[id].desc;
    slot->clip = true;
    slot->align = VV_STRETCH;
    slot->margin = p.margin;
    *(s.row ? &slot->height : &slot->width) = size * shown;
    const float pad = p.padding ? vv_space(t, p.padding, VV_MD) : 0, away = size * (1 - shown);
    VividNode n = {.flow = s.row ? VV_ROW : VV_COLUMN, .align = s.row ? VV_CENTER : VV_STRETCH, .rigid = true,
        .clip = true, .fill = vv_or(p.fill, t->surface), .outline = t->border,
        .gap = p.gap ? vv_space(t, p.gap, VV_MD) : 0, .pad = s.row ? (VividEdges){0, pad, 0,
        pad} : (VividEdges){pad, pad, pad, pad}, .shift = {s.away.x * away, s.away.y * away}};
    if (!p.no_border) n.borders = s.line;
    if (s.row) { n.width = VV_FILL; n.height = size; } else { n.height = VV_FILL; n.width = size; }
    if (p.key || p.id || p.tooltip) { n.id = VV_KEYED(ui, parent, p, p.tooltip); n.tooltip = p.tooltip; }
    return vivid_node(ui, id, n);
}

VividId vivid_shellheader(Vivid *ui, VividId parent, VividShellPart p) {
    return part(ui, parent, p, (Side){"header", 48, true, {0, 0, 1, 0}, {0, -1}});
}

VividId vivid_shellnavbar(Vivid *ui, VividId parent, VividShellPart p) {
    return part(ui, parent, p, (Side){"navbar", 220, false, {0, 1, 0, 0}, {-1, 0}});
}

VividId vivid_shellaside(Vivid *ui, VividId parent, VividShellPart p) {
    return part(ui, parent, p, (Side){"aside", 220, false, {0, 0, 0, 1}, {0, 0}});
}

VividId vivid_shellfooter(Vivid *ui, VividId parent, VividShellPart p) {
    return part(ui, parent, p, (Side){"footer", 28, true, {1, 0, 0, 0}, {0, 0}});
}
