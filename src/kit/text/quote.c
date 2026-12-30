#include "../kit.h"

VividId vivid_blockquote(Vivid *ui, VividId parent, VividBlockquote p) {
    const VividTheme *t = vivid_theme(ui);
    const VividColor accent = vv_surface(t, p.color, VV_TRANSPARENT).ink;
    const float pad = vv_space(t, p.padding, VV_LG), round = vv_corner(t, p.radius);
    const VividKey key = p.key || p.id || p.tooltip ? VV_KEYED(ui, parent, p, p.text) : 0;
    VividNode n = {.id = key, .padding = pad, .gap = t->spacing[1], .corners = {0, round, round, 0},
                   .fill = vivid_alpha(accent, 0.07f), .borders = {0, 0, 0, 3}, .outline = accent};
    VV_PLACE(n, p);
    const VividId box = vivid_node(ui, parent, n);
    vv_icon(ui, box, p.icon, 20, accent);
    const VividId body = VV_NODE(ui, box, .gap = t->spacing[1], .align = VV_STRETCH);
    if (p.text) vivid_label(ui, body, (VividLabel){.text = p.text});
    const VividColor grounds[] = {vivid_mix(t->body, accent, 0.07f), vivid_mix(t->surface, accent, 0.07f)};
    if (p.cite)
        vivid_label(ui, box, (VividLabel){.text = p.cite, .size = VV_SM,
            .color = vv_legible(t->dimmed, grounds, 2)});
    return body;
}
