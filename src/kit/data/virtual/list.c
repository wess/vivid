#include "../data.h"

VividId vivid_virtuallist(Vivid *ui, VividId parent, VividVirtualList p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "virtuallist");
    VividNode n = {.role = VV_LIST, .label = p.label, .focusable = !p.disabled,
        .ring = t->primary, .width = VV_FILL};
    VV_PLACE(n, p);
    if (n.height == 0 && n.max_height <= 0 && n.grow <= 0) n.height = 240;
    return vv_roll(ui, parent, n, (VvRoll){
        .wire = VV_WIRE(key, p), .view = key, .count = p.count, .row = p.row, .identify = p.identify,
            .data = p.data, .height = p.varied ? 0 : p.row_height, .guess = p.row_height, .varied = p.varied,
            .gap = p.gap, .pad = p.padding, .overscan = p.overscan, .follow = p.follow, .bottom = p.bottom,
            .no_bar = p.no_bar, .role = VV_LIST_ITEM, .tells = true});
}
