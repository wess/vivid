#include "choice.h"

VividId vivid_checkbox(Vivid *ui, VividId parent, VividCheckbox p) {
    const VvWire wire = VV_WIRE(VV_KEYED(ui, parent, p, p.label ? p.label : "Checkbox"), p);
    VividNode n = {.role = VV_CHECKBOX, .id = wire.key, .focusable = true, .disabled = p.disabled,
                   .handler = vv_choice_flip, .context = vivid_copy(ui, &wire, sizeof(wire))};
    VV_PLACE(n, p);
    return vv_choice_mark(ui, parent, n, (VvMark){.label = p.label, .note = p.note, .checked = p.checked,
                   .mixed = p.indeterminate, .color = p.color, .size = p.size});
}

VividId vivid_checkboxgroup(Vivid *ui, VividId parent, VividCheckboxGroup p) {
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "Options");
    VvGroup *g = vv_choice_group(ui, (VvGroup){.wire = VV_WIRE(key, p), .options = p.options,
        .count = p.count, .checked = p.checked, .multiple = true});
    if (!g) return VV_NONE;
    VividNode box = {.id = key, .label = p.label};
    VV_PLACE(box, p);
    const VividId inner = vv_field(ui, parent, box, VV_FIELD_OF(p));
    const VividId list = VV_NODE(ui, inner, .flow = p.across ? VV_ROW : VV_COLUMN, .wrap = p.across,
        .row_gap = vivid_theme(ui)->spacing[0], .column_gap = 20, .pad = {4, 0, 4, 0});
    for (size_t i = 0; i < g->count; ++i)
        vv_choice_mark(ui, list, vv_choice_node(g, i, VV_CHECKBOX), (VvMark){.label = g->options[i].label,
            .note = g->options[i].detail, .checked = vv_choice_on(g, i), .color = p.color, .size = p.size});
    return inner;
}
