#include "dialog.h"

static bool agree(Vivid *ui, const VividEvent *e, void *context) {
    if (e->kind != VV_PRESS) return false;
    vv_send(ui, &((const VvShut *)context)->wire, (VividEvent){.kind = VV_SUBMIT});
    return true;
}

VividId vivid_confirmmodal(Vivid *ui, VividId parent, VividConfirmModal p) {
    if (!p.open) return VV_NONE;
    VvModal m;
    p.id = VV_KEYED(ui, parent, p, p.title ? p.title : p.message);
    const VividModal modal = {
        .title = p.title, .id = p.id, .open = true, .size = p.size, .action = p.action, .index = p.index,
        .on = p.on, .context = p.context, .disabled = p.disabled, .width = p.width, .height = p.height,
        .min_width = p.min_width, .max_width = p.max_width, .min_height = p.min_height,
        .max_height = p.max_height, .margin = p.margin, .padding = p.padding, .radius = p.radius,
    };
    if (!vv_modal(ui, parent, modal, &m)) return VV_NONE;
    if (p.message) vivid_label(ui, m.body, (VividLabel){.text = p.message, .size = VV_SM, .dimmed = true});
    const VividId foot = VV_NODE(ui, m.box, .flow = VV_ROW, .wrap = true, .justify = VV_ALIGN_END, .gap = 12,
        .rigid = true, .pad = {0, m.pad, m.pad, m.pad});
    vivid_pushbutton(ui, foot, (VividPushButton){.label = p.cancel ? p.cancel : "Cancel",
        .id = vivid_subkey(p.id, "cancel"), .variant = VV_NEUTRAL, .on = vv_shut_press, .context = m.shut,
        .autofocus = p.danger});
    vivid_pushbutton(ui, foot, (VividPushButton){.label = p.confirm ? p.confirm : "Confirm",
        .id = vivid_subkey(p.id, "confirm"), .color = p.danger ? VV_RED : (VividColor){0}, .on = agree,
        .context = m.shut, .autofocus = !p.danger});
    return m.body;
}
