#include "ai.h"
#include "../button/target.h"

VividId vivid_citation(Vivid *ui, VividId parent, VividCitation p) {
    const VividTheme *t = vivid_theme(ui);
    const float size = vv_letters(t, p.size, VV_XS), height = roundf(size * 1.7f);
    const char *number = vivid_format(ui, "%u", p.number);
    const VividKey key = VV_KEYED(ui, parent, p, vivid_format(ui, "Source %u", p.number));
    const bool live = p.action || p.on, lit = live && !p.disabled && vivid_key_hovered(ui, key);
    VividNode n = {.flow = VV_ROW, .align = VV_CENTER, .justify = VV_CENTER, .gap = 4, .height = height,
        .pad = {0, 6, 0, 6}, .radius = height / 2, .fill = t->hover, .max_width = 240,
        .fade = p.disabled ? 0.5f : 0, .label = p.label ? vivid_format(ui, "Source %u, %s", p.number,
        p.label) : vivid_format(ui, "Source %u", p.number)};
    if (live) {
        n.role = VV_BUTTON;
        n.height = fmaxf(height, VV_TARGET);
        n.ring = t->primary;
        VV_CONTROL(n, key, p);
    } else if (p.key || p.id || p.tooltip) n.id = key;
    VV_PLACE(n, p);
    const VividId chip = vivid_node(ui, parent, n);
    const VividId face = live ? vv_inset(ui, chip, VV_FILL, height) : chip;
    const VividColor ink = lit ? vv_ink(t, VV_ACCENT) : t->text;
    VividNode figure = vv_line(t, number, size, ink);
    figure.rigid = true;
    vivid_node(ui, face, figure);
    if (!p.label) return chip;
    VividNode label = vv_line(t, p.label, size, lit ? ink : vv_ink(t, VV_DIMMED));
    label.ellipsis = true;
    vivid_node(ui, face, label);
    return chip;
}
