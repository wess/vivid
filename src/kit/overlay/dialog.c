#include "dialog.h"

bool vv_shut_press(Vivid *ui, const VividEvent *e, void *context) {
    if (e->kind != VV_PRESS) return false;
    vv_send(ui, &((const VvShut *)context)->wire, (VividEvent){.kind = VV_DISMISS});
    return true;
}

VividId vv_dialog(Vivid *ui, VividId box, VvShut *s, VvHead h) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = s->wire.key;
    const bool headed = h.title || !h.no_close;
    const float close = fmaxf(0, h.pad - 4);
    if (headed) {
        const VividId head = VV_NODE(ui, box, .flow = VV_ROW, .align = VV_CENTER, .rigid = true, .gap = 12,
                                     .pad = {close, h.no_close ? h.pad : close, 0, h.pad});
        VividNode title = vv_line(t, h.title ? h.title : "", t->text_size[2], t->text);
        title.role = VV_HEADING;
        title.weight = 600;
        title.width = VV_FLEX(1);
        title.wrap = true;
        vivid_node(ui, head, title);
        if (!h.no_close)
            vivid_actionicon(ui, head, (VividActionIcon){.icon = "x", .id = vivid_subkey(key, "close"),
                .on = vv_shut_press, .context = s, .label = "Close"});
    }
    return VV_NODE(ui, box, .role = VV_SCROLL, .id = vivid_subkey(key, "body"), .keep_scroll = true,
                   .align = VV_STRETCH, .pad = {headed ? close : h.pad, h.pad, h.pad, h.pad}, .gap = 12);
}
