#include "note.h"

static bool shut(Vivid *ui, const VividEvent *e, void *context) {
    if (e->kind != VV_PRESS) return false;
    vv_send(ui, context, (VividEvent){.kind = VV_DISMISS});
    return true;
}

static void line(Vivid *ui, VividId words, const char *text, VividColor ink, unsigned weight) {
    const VividTheme *t = vivid_theme(ui);
    VividNode n = vv_line(t, text, t->text_size[1], ink);
    n.line_height = t->line_height;
    n.weight = weight;
    n.wrap = true;
    vivid_node(ui, words, n);
}

VividId vv_note(Vivid *ui, VividId row, VvNote n) {
    const float height = vivid_theme(ui)->text_size[1] * vivid_theme(ui)->line_height;
    if (vv_icon_drawn(n.icon)) {
        const VividId icon = VV_NODE(ui, row, .height = height, .justify = VV_CENTER, .rigid = true);
        vv_icon(ui, icon, n.icon, 18, n.accent);
    }
    const VividId words = VV_NODE(ui, row, .width = VV_FLEX(1), .gap = 2, .align = VV_STRETCH);
    if (n.title) line(ui, words, n.title, n.ink, 700);
    if (n.message) line(ui, words, n.message, n.text, 0);
    VvWire *wire = n.shut ? vivid_copy(ui, n.shut, sizeof(*wire)) : NULL;
    if (wire) {
        const float side = fmaxf(vv_square(VV_SM, VV_SM), 24);
        vivid_actionicon(ui, row, (VividActionIcon){.icon = "x", .label = "Close",
            .id = vivid_subkey(wire->key, "close"), .size = VV_SM, .color = n.dimmed,
            .disabled = wire->disabled, .on = shut, .context = wire, .margin = {(height - side) / 2, -4,
            (height - side) / 2, 0}});
    }
    return words;
}

VividNode vv_note_card(const VividTheme *t) {
    return (VividNode){
        .role = VV_ALERT, .flow = VV_ROW, .align = VV_START, .gap = 12, .padding = t->spacing[2],
        .fill = t->surface, .radius = vv_corner(t, VV_MD), .border = 1, .outline = t->border, .shadow = 14,
        .shadow_y = 5, .spread = -3, .shade = VV_RGBA(0x000000, t->dark ? 0.4f : 0.12f),
    };
}

void vv_note_bar(Vivid *ui, VividId card, VividColor accent) {
    VV_NODE(ui, card, .width = 4, .min_height = 38, .rigid = true, .radius = 2, .fill = accent,
        .self = VV_SELF_STRETCH);
}
