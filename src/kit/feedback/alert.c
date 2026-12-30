#include "note.h"

VividId vivid_alert(Vivid *ui, VividId parent, VividAlert p) {
    const VividTheme *t = vivid_theme(ui);
    const VividVariant variant = p.variant ? p.variant : VV_LIGHT;
    const VvSurface s = vv_surface(t, p.color, variant);
    const bool own = variant == VV_FILLED || variant == VV_WHITE;
    VividNode n = {
        .role = VV_ALERT, .label = p.title ? p.title : p.message, .flow = VV_ROW, .align = VV_START,
        .gap = 10, .padding = t->spacing[2], .radius = vv_corner(t, VV_MD), .fill = s.fill,
        .border = s.border.a > 0, .outline = s.border,
    };
    if (p.key || p.id || p.tooltip || p.closable)
        n.id = VV_KEYED(ui, parent, p, p.title ? p.title : p.message);
    VV_PLACE(n, p);
    const VividId row = vivid_node(ui, parent, n);
    const VvWire wire = VV_WIRE(n.id, p);
    return vv_note(ui, row, (VvNote){.title = p.title, .message = p.message, .icon = p.icon, .accent = s.ink,
        .ink = s.ink, .text = own ? s.ink : t->text, .dimmed = own ? s.ink : t->dimmed,
        .shut = p.closable ? &wire : NULL});
}
