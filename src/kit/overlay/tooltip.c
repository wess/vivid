#include "hover.h"
#include "items.h"

VividId vivid_tooltip(Vivid *ui, VividId parent, VividTooltip p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey from = vv_hover_from(ui, parent, p.from);
    const VividKey key = p.id ? p.id : p.key ? vivid_key(p.key) : vivid_subkey(from, "tooltip");
    VvHover *h = from ? vivid_state(ui, vivid_subkey(key, "hover"), sizeof(*h), NULL) : NULL;
    double *last = vivid_state(ui, vivid_key("vivid tooltip"), sizeof(*last), NULL);
    if (!h || !last) return VV_NONE;
    if (vivid_key_pressed(ui, from)) h->hidden = true;
    const bool over = !p.disabled &&
        (vivid_key_hovered(ui, from) || (ui->focus_visible && vivid_key_focused(ui, from)));
    const bool warm = *last > 0 && ui->time - *last < 0.3;
    const bool open = vv_hover(ui, h, over, warm ? 0 : vv_delay(p.delay, 0.5), 0);
    if (open) *last = ui->time;
    if (!open) return VV_NONE;
    VividNode n = {
        .role = VV_TOOLTIP, .id = key, .label = p.label, .layer = 100000, .anchor_to = from,
        .anchor = p.placement ? p.placement : VV_BELOW, .anchor_gap = 6, .hit = VV_HIT_NONE, .pad = {6, 10, 6,
        10}, .gap = 4, .max_width = 320, .radius = vv_corner(t, VV_SM),
        .fill = t->palette[VV_HUE_DARK][t->dark ? 4 : 9], .shadow = 12, .shadow_y = 3,
        .shade = VV_RGBA(0x000000, t->dark ? 0.45f : 0.2f),
    };
    VV_PLACE(n, p);
    n.margin = (VividEdges){0};
    const VividId id = vivid_node(ui, parent, n);
    if (!p.label && !p.shortcut) return id;
    const VividColor white = {1, 1, 1, 1};
    const VividId row = VV_NODE(ui, id, .flow = VV_ROW, .gap = 10, .align = VV_CENTER);
    if (p.label) {
        VividNode text = vv_line(t, p.label, t->text_size[1], white);
        text.wrap = true;
        vivid_node(ui, row, text);
    }
    if (p.shortcut)
        vivid_node(ui, row, vv_line(t, vv_strokes(ui, p.shortcut), t->text_size[0],
            vivid_alpha(white, 0.7f)));
    return id;
}
