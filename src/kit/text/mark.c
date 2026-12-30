#include "../kit.h"

VividId vivid_mark(Vivid *ui, VividId parent, VividMarked p) {
    const VividTheme *t = vivid_theme(ui);
    const VividColor color = vv_or(p.color, VV_YELLOW);
    const bool family = color.a < 0 && color.r < VV_HUES;
    const unsigned hue = family && color.r > 0 ? (unsigned)color.r : 0;
    const VividColor fill = !family ? vivid_alpha(vv_solid(t, color), 0.35f) :
        t->dark ? vivid_alpha(t->palette[hue][5], 0.35f) : t->palette[hue][2];
    const VividColor solid = vivid_alpha(fill, 1), grounds[] = {vivid_mix(t->body, solid, fill.a),
        vivid_mix(t->surface, solid, fill.a)};
    VividNode n = vv_line(t, p.text ? p.text : "", vv_letters(t, p.size, VV_MD),
        vv_legible(t->text, grounds, 2));
    n.fill = fill;
    n.radius = t->radius[0];
    n.pad = (VividEdges){0, 4, 0, 4};
    n.wrap = true;
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.text);
    VV_PLACE(n, p);
    return vivid_node(ui, parent, n);
}
