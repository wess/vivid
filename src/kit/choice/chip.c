#include "choice.h"

bool vv_choice_flip(Vivid *ui, const VividEvent *e, void *context) {
    if (e->kind != VV_PRESS) return false;
    vv_send(ui, context, (VividEvent){.kind = VV_CHANGE, .value = e->value});
    return true;
}

static VividId choice_pill(Vivid *ui, VividId parent, VividNode n, bool checked,
                           VividColor color, VividScale size) {
    static const struct { float height, pad, letters; } sizes[] = {{24, 10, 11}, {28, 12, 12}, {32, 16, 14},
        {38, 20, 16}, {44, 24, 18}};
    const VividTheme *t = vivid_theme(ui);
    const unsigned step = vv_step(size, VV_MD);
    const VvSurface soft = vv_surface(t, color, VV_LIGHT), line = vv_surface(t, color, VV_OUTLINE);
    const bool lit = !n.disabled && vivid_key_hovered(ui, n.id);
    n.flow = VV_ROW;
    n.align = n.justify = VV_CENTER;
    n.gap = 6;
    n.height = sizes[step].height;
    n.pad = VV_XY(sizes[step].pad, 0);
    n.radius = sizes[step].height / 2;
    n.rigid = true;
    n.border = 1;
    n.outline = checked ? line.border : t->border;
    n.fill = checked ? lit ? soft.hover : soft.fill : lit ? t->hover : t->surface;
    n.ring = t->primary;
    n.checked = checked;
    n.fade = n.disabled ? 0.5f : 0;
    const VividColor ink = checked ? soft.ink : t->text;
    const VividId id = vivid_node(ui, parent, n);
    if (checked) vv_icon(ui, id, "check", sizes[step].letters + 1, ink);
    VividNode label = vv_line(t, n.label ? n.label : "", sizes[step].letters, ink);
    label.weight = 500;
    label.ellipsis = true;
    vivid_node(ui, id, label);
    return id;
}

VividId vivid_chip(Vivid *ui, VividId parent, VividChip p) {
    const VvWire wire = VV_WIRE(VV_KEYED(ui, parent, p, p.label ? p.label : "Chip"), p);
    VividNode n = {.role = VV_CHECKBOX, .id = wire.key, .label = p.label, .focusable = true,
        .disabled = p.disabled, .handler = vv_choice_flip, .context = vivid_copy(ui, &wire, sizeof(wire))};
    VV_PLACE(n, p);
    return choice_pill(ui, parent, n, p.checked, p.color, p.size);
}

VividId vivid_chipgroup(Vivid *ui, VividId parent, VividChipGroup p) {
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "Options");
    VvGroup *g = vv_choice_group(ui, (VvGroup){.wire = VV_WIRE(key, p), .options = p.options,
        .count = p.count, .selected = p.selected, .checked = p.checked, .multiple = p.multiple,
        .clearable = p.clearable});
    if (!g) return VV_NONE;
    VividNode box = {.id = key, .label = p.label};
    VV_PLACE(box, p);
    const VividId inner = vv_field(ui, parent, box, VV_FIELD_OF(p));
    const VividId list = VV_NODE(ui, inner, .flow = VV_ROW, .wrap = true, .gap = 8, .pad = {4, 0, 2, 0});
    for (size_t i = 0; i < g->count; ++i)
        choice_pill(ui, list, vv_choice_node(g, i, p.multiple ? VV_CHECKBOX : VV_RADIO),
            vv_choice_on(g, i), p.color, p.size);
    return inner;
}
