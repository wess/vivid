#include "surface.h"

VividId vivid_indicator(Vivid *ui, VividId parent, VividIndicator p) {
    const VividTheme *t = vivid_theme(ui);
    VividNode n = {.self = VV_SELF_START, .align = VV_STRETCH};
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, "indicator");
    VV_PLACE(n, p);
    const VividId box = vivid_node(ui, parent, n), holder = VV_NODE(ui, box, .align = VV_STRETCH);
    if (p.hidden) return holder;
    const VvSurface s = vv_surface(t, vv_or(p.color, VV_RED), VV_FILLED);
    const bool labelled = p.label && *p.label;
    const float side = labelled ? 16 : 10, out = labelled ? 4 : 2;
    const VividId mark = VV_NODE(ui, box, .absolute = true, .rigid = true, .x_fraction = 1, .x = out,
        .y = -out, .height = side, .min_width = side, .pad = {0, labelled ? 4 : 0, 0, labelled ? 4 : 0},
        .radius = 8, .fill = s.fill, .align = VV_CENTER, .justify = VV_CENTER, .hit = VV_HIT_NONE);
    if (labelled) {
        VividNode text = vv_line(t, p.label, 10, s.ink);
        text.bold = true;
        vivid_node(ui, mark, text);
    }
    return holder;
}

VividId vivid_themeicon(Vivid *ui, VividId parent, VividThemeIcon p) {
    static const float sides[] = {16, 22, 28, 38, 52};
    const VividTheme *t = vivid_theme(ui);
    const VvSurface s = vv_surface(t, p.color, p.variant ? p.variant : VV_FILLED);
    const float side = sides[vv_step(p.size, VV_MD)];
    VividNode n = {.role = p.label ? VV_IMAGE : VV_GROUP, .label = p.label, .width = side, .height = side,
        .rigid = true, .align = VV_CENTER, .justify = VV_CENTER, .radius = vv_corner(t, p.radius),
        .fill = s.fill, .border = s.border.a > 0, .outline = s.border};
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.label ? p.label : p.icon);
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    vv_icon(ui, id, p.icon, roundf(side * 0.52f), s.ink);
    return id;
}
