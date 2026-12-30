#include "../internal.h"

static const double delay = 0.5, warm = 0.3;

void vv_tooltip(Vivid *ui) {
    VividId found = 0;
    unsigned depth = VV_PATH_KEYS;
    for (VividId id = 1; ui->hover_count && !ui->drag.live && id <= ui->count; ++id) {
        const VvNode *n = &ui->nodes[id];
        if (!n->desc.tooltip || !*n->desc.tooltip || !n->key) continue;
        for (unsigned i = 0; i < depth; ++i)
            if (i < ui->hover_count && ui->hover[i] == n->key) { found = id; depth = i; }
    }
    const VividKey key = found ? ui->nodes[found].key : 0;
    if (ui->tip.shown) ui->tip.last = ui->time;
    if (ui->tip.key != key) {
        const bool soon = ui->tip.last > 0 && ui->time - ui->tip.last < warm;
        ui->tip.key = key;
        ui->tip.shown = key && soon;
        ui->tip.since = ui->time;
    }
    if (!key || ui->primary_down) return;
    if (!ui->tip.shown) {
        if (ui->tip.since + delay > ui->time) { vivid_animate_at(ui, ui->tip.since + delay); return; }
        ui->tip.shown = true;
    }
    const bool dark = ui->hub->dark;
    vivid_node(ui, VV_ROOT, (VividNode){
        .role = VV_TOOLTIP, .layer = 100000, .anchor = VV_BELOW, .anchor_to = key, .anchor_gap = 6,
            .hit = VV_HIT_NONE, .text = ui->nodes[found].desc.tooltip, .font_size = 12, .wrap = true,
            .max_width = 320, .padding = 5, .pad = {0, 3, 0, 3}, .radius = 5, .border = 1,
            .fill = dark ? VV_COLOR(0x2e2e2e) : VV_COLOR(0xffffff),
            .ink = dark ? VV_COLOR(0xe9ecef) : VV_COLOR(0x212529),
            .outline = dark ? VV_COLOR(0x424242) : VV_COLOR(0xdee2e6),
            .shade = VV_RGBA(0x000000, 0.25f), .shadow = 8});
}
