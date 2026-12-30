#include "pane.h"

float vv_split_ratio(float position, float extent, float handle, float min_first, float min_second) {
    const float room = fmaxf(extent - handle, 1), low = fminf(min_first, room),
        high = fmaxf(room - min_second, low);
    return vv_clamp(position - handle / 2, low, high) / room;
}

VividId vv_divider(Vivid *ui, VividId parent, VvDivider d) {
    const VividTheme *t = vivid_theme(ui);
    const bool lit = !d.disabled && (vivid_key_hovered(ui, d.key) || ui->capture == d.key);
    VividNode n = {.id = d.key, .role = VV_SEPARATOR, .label = d.label, .align = VV_CENTER,
        .justify = VV_CENTER, .rigid = true, .value = d.at, .focusable = !d.disabled, .ring = t->primary,
        .handler = d.disabled ? NULL : d.handler, .context = d.context, .listen = VV_LISTEN(VV_DRAG),
        .fill = lit ? vivid_alpha(t->primary, 0.35f) : (VividColor){0}};
    VividNode line = {.fill = t->border, .rigid = true};
    if (d.vertical) {
        n.flow = VV_COLUMN;
        n.height = d.size;
        n.width = VV_FILL;
        n.cursor = VV_CURSOR_ROW;
        line.height = 1;
        line.width = VV_FILL;
    } else {
        n.flow = VV_ROW;
        n.width = d.size;
        n.height = VV_FILL;
        n.cursor = VV_CURSOR_COLUMN;
        line.width = 1;
        line.height = VV_FILL;
    }
    if (d.disabled) n.cursor = VV_CURSOR_AUTO;
    const VividId id = vivid_node(ui, parent, n);
    vivid_node(ui, id, line);
    return id;
}
