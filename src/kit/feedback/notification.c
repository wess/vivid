#include "note.h"

VividId vivid_notification(Vivid *ui, VividId parent, VividNotification p) {
    const VividTheme *t = vivid_theme(ui);
    const VividColor accent = vv_solid(t, p.color);
    VividNode n = vv_note_card(t);
    n.label = p.title ? p.title : p.message;
    n.width = 360;
    if (p.key || p.id || p.tooltip || p.closable) n.id = VV_KEYED(ui, parent, p, n.label);
    VV_PLACE(n, p);
    const VividId card = vivid_node(ui, parent, n);
    const VvWire wire = VV_WIRE(n.id, p);
    vv_note_bar(ui, card, accent);
    return vv_note(ui, card, (VvNote){.title = p.title, .message = p.message, .icon = p.icon,
        .accent = accent, .ink = t->text, .text = t->dimmed, .dimmed = t->dimmed,
        .shut = p.closable ? &wire : NULL});
}
