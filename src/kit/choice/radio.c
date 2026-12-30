#include "choice.h"

typedef struct { VvWire wire; bool checked; } Dot;

static bool pick(Vivid *ui, const VividEvent *e, void *context) {
    const Dot *r = context;
    if (e->kind != VV_PRESS) return false;
    if (!r->checked) vv_send(ui, &r->wire, (VividEvent){.kind = VV_CHANGE, .value = 1});
    return true;
}

VividId vivid_radio(Vivid *ui, VividId parent, VividRadio p) {
    const Dot made = {VV_WIRE(VV_KEYED(ui, parent, p, p.label ? p.label : "Radio"), p), p.checked};
    VividNode n = {.role = VV_RADIO, .id = made.wire.key, .focusable = true, .disabled = p.disabled,
                   .handler = pick, .context = vivid_copy(ui, &made, sizeof(made))};
    VV_PLACE(n, p);
    return vv_choice_mark(ui, parent, n, (VvMark){.label = p.label, .note = p.note, .checked = p.checked,
                   .round = true, .color = p.color, .size = p.size});
}

VividId vivid_radiogroup(Vivid *ui, VividId parent, VividRadioGroup p) {
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "Options");
    VvGroup *g = vv_choice_group(ui, (VvGroup){.wire = VV_WIRE(key, p), .options = p.options,
        .count = p.count, .selected = p.selected});
    if (!g) return VV_NONE;
    VividNode box = {.id = key, .label = p.label};
    VV_PLACE(box, p);
    const VividId inner = vv_field(ui, parent, box, VV_FIELD_OF(p));
    const VividId list = VV_NODE(ui, inner, .flow = p.across ? VV_ROW : VV_COLUMN, .wrap = p.across,
        .row_gap = vivid_theme(ui)->spacing[0], .column_gap = 20, .pad = {4, 0, 4, 0});
    for (size_t i = 0; i < g->count; ++i)
        vv_choice_mark(ui, list, vv_choice_node(g, i, VV_RADIO), (VvMark){.label = g->options[i].label,
                .note = g->options[i].detail, .checked = vv_choice_on(g, i), .round = true, .color = p.color,
                .size = p.size});
    return inner;
}
