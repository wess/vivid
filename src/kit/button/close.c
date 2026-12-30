#include "target.h"

VividId vivid_closebutton(Vivid *ui, VividId parent, VividCloseButton p) {
    const VividTheme *t = vivid_theme(ui);
    const char *label = p.label ? p.label : "Close";
    const float side = vv_square(p.size, VV_MD), target = fmaxf(side, VV_TARGET);
    const VividKey key = VV_KEYED(ui, parent, p, label);
    const bool lit = !p.disabled && (vivid_key_hovered(ui, key) || vivid_key_focused(ui, key));
    VividNode n = {
        .role = VV_BUTTON, .label = label, .align = VV_CENTER, .justify = VV_CENTER, .width = target,
        .height = target, .rigid = true, .radius = vv_corner(t, p.radius ? p.radius : VV_SM),
        .ring = t->primary, .fill = vivid_key_hovered(ui, key) && !p.disabled ? t->hover : (VividColor){0},
        .fade = p.disabled ? 0.5f : 0,
    };
    VV_CONTROL(n, key, p);
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    const VividId face = side < target ? vv_inset(ui, id, p.width != 0 ? VV_FILL : side,
        p.height != 0 ? VV_FILL : side) : id;
    vv_icon(ui, face, "x", floorf(side / 2) + (side < 30 ? 2 : 0), lit ? t->text : t->dimmed);
    return id;
}
