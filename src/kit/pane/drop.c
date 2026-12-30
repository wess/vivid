#include "pane.h"

VividPaneSide vv_drop_side(VividRect r, VividPoint at) {
    const float left = at.x - r.x, right = r.x + r.w - at.x, up = at.y - r.y, down = r.y + r.h - at.y;
    const float zone = fminf(r.w, r.h) * 0.28f, near = fminf(fminf(left, right), fminf(up, down));
    if (near < 0 || near >= zone) return VV_PANE_CENTER;
    return near == left ? VV_PANE_LEFT : near == right ? VV_PANE_RIGHT :
        near == up ? VV_PANE_UP : VV_PANE_DOWN;
}

void vv_drop_overlay(Vivid *ui, VividId parent, VividPaneSide side) {
    const VividColor ink = vivid_theme(ui)->primary;
    VividNode n = {.absolute = true, .width_fraction = 1, .height_fraction = 1,
        .fill = vivid_alpha(ink, 0.2f), .border = 2, .outline = ink, .hit = VV_HIT_NONE};
    if (side == VV_PANE_LEFT || side == VV_PANE_RIGHT) n.width_fraction = 0.5f;
    if (side == VV_PANE_UP || side == VV_PANE_DOWN) n.height_fraction = 0.5f;
    if (side == VV_PANE_RIGHT) n.x_fraction = 1;
    if (side == VV_PANE_DOWN) n.y_fraction = 1;
    vivid_node(ui, parent, n);
}
