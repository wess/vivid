#include "surface.h"

VividId vivid_card(Vivid *ui, VividId parent, VividCard p) {
    const VividTheme *t = vivid_theme(ui);
    VividNode n = {
        .fill = t->surface, .padding = vv_space(t, p.padding, VV_LG), .gap = vv_space(t, p.gap, VV_SM),
        .radius = vv_corner(t, p.radius ? p.radius : VV_MD), .border = !p.no_border, .outline = t->border,
        .align = vv_aligned(p.align, VV_STRETCH),
    };
    vv_raise(t, &n, p.shadow ? p.shadow : VV_SM);
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, "card");
    VV_PLACE(n, p);
    return vivid_node(ui, parent, n);
}

VividId vivid_cardsection(Vivid *ui, VividId parent, VividCardSection p) {
    const VividTheme *t = vivid_theme(ui);
    const bool known = parent && parent <= ui->count;
    const VvNode *card = known ? &ui->nodes[parent] : NULL;
    const VividNode *d = card ? &card->desc : NULL;
    const bool first = card && !card->first;
    const float pad = d ? d->padding : 0, round = d ? fmaxf(0, d->radius - d->border) : 0;
    VividNode n = {
        .flow = p.flow, .align = vv_aligned(p.align, VV_STRETCH), .justify = p.justify, .fill = p.fill,
        .gap = p.gap ? vv_space(t, p.gap, VV_SM) : 0, .outline = t->border, .borders = {p.border && !first, 0,
        p.border && !p.last, 0}, .self = VV_SELF_STRETCH, .corners = {first ? round : 0, first ? round : 0,
        p.last ? round : 0, p.last ? round : 0},
    };
    if (p.padding) {
        const float room = vv_space(t, p.padding, VV_MD);
        n.pad = (VividEdges){room, pad, room, pad};
    }
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, "section");
    VV_PLACE(n, p);
    n.margin = (VividEdges){first ? -pad : 0, -pad, p.last ? -pad : 0, -pad};
    return vivid_node(ui, parent, n);
}
