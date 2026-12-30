#include "../kit.h"
#include <vivid/kit/surface.h>

VividId vivid_paper(Vivid *ui, VividId parent, VividPaper p) {
    static const float shadows[] = {3, 6, 12, 20, 32};
    const VividTheme *t = vivid_theme(ui);
    const bool raised = p.shadow >= VV_XS && p.shadow <= VV_XL;
    VividNode n = {
        .flow = p.flow, .align = p.align, .justify = p.justify, .fill = t->surface,
        .padding = vv_space(t, p.padding, VV_MD), .gap = p.gap ? vv_space(t, p.gap, VV_MD) : 0,
        .radius = vv_corner(t, p.radius), .border = p.border, .outline = t->border,
        .shadow = raised ? shadows[vv_step(p.shadow, VV_SM)] : 0,
        .shadow_y = raised ? shadows[vv_step(p.shadow, VV_SM)] / 4 : 0,
        .shade = VV_RGBA(0x000000, t->dark ? 0.4f : 0.12f),
    };
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.tooltip);
    VV_PLACE(n, p);
    return vivid_node(ui, parent, n);
}
