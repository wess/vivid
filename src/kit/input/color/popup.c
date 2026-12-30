#include "color.h"

static bool panel(Vivid *ui, const VividEvent *e, void *context) {
    VvColorBox *b = context;
    if (e->kind == VV_OUTSIDE && vivid_key_hovered(ui, vivid_subkey(b->wire.key, "swatch"))) return false;
    if (e->kind != VV_OUTSIDE && e->kind != VV_DISMISS) return false;
    vv_color_open(ui, b, false);
    return true;
}

void vv_color_popup(Vivid *ui, VividId parent, VvColorBox *b) {
    VividNode n = vv_panel(ui, parent, vivid_subkey(b->wire.key, "panel"));
    n.role = VV_DIALOG;
    n.label = "Pick a color";
    n.anchor_to = vv_frame_key(b->wire.key);
    n.trap = true;
    n.tab_index = 0;
    n.handler = panel;
    n.context = b;
    n.max_height = 420;
    const VividId outer = vivid_node(ui, parent, n);
    const VividId id = VV_NODE(ui, outer, .role = VV_SCROLL, .id = vivid_subkey(b->wire.key, "parts"),
        .keep_scroll = true, .width = VV_COLOR_WIDTH + 20, .padding = 10, .gap = 10, .align = VV_STRETCH);
    if (!b->plain) vv_color_sliders(ui, id, b);
    vv_color_swatches(ui, id, b);
}
