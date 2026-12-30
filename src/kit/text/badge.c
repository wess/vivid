#include "../kit.h"

VividId vivid_badge(Vivid *ui, VividId parent, VividBadge p) {
    static const VvMetrics sizes[] = {{16, 6, 10}, {18, 8, 10}, {20, 10, 11}, {26, 12, 13}, {32, 16, 16}};
    const VividTheme *t = vivid_theme(ui);
    const VvMetrics m = sizes[vv_step(p.size, VV_MD)];
    const VvSurface s = vv_surface(t, p.color, p.variant ? p.variant : VV_LIGHT);
    VividNode n = {
        .flow = VV_ROW, .align = VV_CENTER, .justify = VV_CENTER, .gap = m.pad / 2, .height = m.height,
        .pad = {0, m.pad, 0, m.pad}, .min_width = m.height,
        .radius = vv_corner(t, p.radius ? p.radius : VV_SCALE_FULL), .fill = s.fill,
        .border = s.border.a > 0, .outline = s.border,
    };
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.label);
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    const float side = roundf(m.text * 0.6f);
    if (p.dot)
        VV_NODE(ui, id, .width = side, .height = side, .rigid = true, .radius = side / 2, .fill = s.ink);
    vv_icon(ui, id, p.icon, m.text + 1, s.ink);
    if (p.label && *p.label) {
        VividNode text = vv_line(t, p.label, m.text, s.ink);
        text.bold = text.ellipsis = true;
        vivid_node(ui, id, text);
    }
    return id;
}
