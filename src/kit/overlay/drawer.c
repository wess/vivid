#include "dialog.h"

VividId vivid_drawer(Vivid *ui, VividId parent, VividDrawer p) {
    static const float sizes[] = {240, 300, 360, 480, 640};
    const VividTheme *t = vivid_theme(ui);
    const VvShut shut = {VV_WIRE(VV_KEYED(ui, parent, p, p.title), p), p.sticky};
    const float in = vivid_visibility(ui, shut.wire.key, p.open, 0.2f, VV_EASE_OUT_CUBIC);
    if (!(in > 0)) return VV_NONE;
    VvShut *s = vivid_copy(ui, &shut, sizeof(shut));
    if (!s) return VV_NONE;
    const bool across = p.side == VV_DRAWER_TOP || p.side == VV_DRAWER_BOTTOM;
    const bool end = p.side == VV_DRAWER_RIGHT || p.side == VV_DRAWER_BOTTOM;
    const float size = sizes[vv_step(p.size, VV_MD)], edge = t->dark;
    VividNode scrim = vv_scrim(ui, parent, s, (t->dark ? 0.6f : 0.5f) * in);
    vv_scrim_leave(ui, &scrim, p.open);
    const VividId behind = vivid_node(ui, parent, scrim);
    VividNode n = {
        .role = VV_DIALOG, .label = p.title, .id = vivid_subkey(shut.wire.key, "dialog"),
        .fill = t->surface, .shadow = 32,
        .shade = VV_RGBA(0x000000, 0.35f * in), .hit = VV_HIT_BLOCK, .align = VV_STRETCH,
        .clip = true, .outline = t->border,
        .width = across ? VV_FILL : size, .height = across ? size : VV_FILL, .absolute = true,
        .borders = {p.side == VV_DRAWER_BOTTOM ? edge : 0, p.side == VV_DRAWER_LEFT ? edge : 0,
        p.side == VV_DRAWER_TOP ? edge : 0,
                    p.side == VV_DRAWER_RIGHT ? edge : 0},
    };
    VV_PLACE(n, p);
    n.margin = (VividEdges){0};
    const float away = (1 - in) * (across ? n.height : n.width) * (end ? 1 : -1);
    if (across) { n.y = away; n.y_fraction = end; }
    else { n.x = away; n.x_fraction = end; }
    const VividId box = vivid_node(ui, behind, n);
    return vv_dialog(ui, box, s, (VvHead){p.title, p.no_close, vv_space(t, p.padding, VV_LG)});
}
