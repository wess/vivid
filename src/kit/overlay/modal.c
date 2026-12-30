#include "dialog.h"

bool vv_modal(Vivid *ui, VividId parent, VividModal p, VvModal *made) {
    static const float widths[] = {320, 380, 440, 620, 780};
    const VividTheme *t = vivid_theme(ui);
    const VvShut shut = {VV_WIRE(VV_KEYED(ui, parent, p, p.title), p), p.sticky};
    VvShut *s = vivid_copy(ui, &shut, sizeof(shut));
    if (!s) return false;
    VividNode scrim = vv_scrim(ui, parent, s, t->dark ? 0.6f : 0.5f);
    scrim.align = scrim.justify = VV_CENTER;
    scrim.padding = 24;
    const VividId behind = vivid_node(ui, parent, scrim);
    VividNode n = {
        .role = VV_DIALOG, .label = p.title, .id = vivid_subkey(shut.wire.key, "dialog"),
        .width = widths[vv_step(p.size, VV_MD)],
        .fill = t->surface, .radius = vv_corner(t, p.radius ? p.radius : VV_MD), .shadow = 32,
        .shadow_y = 8, .clip = true,
        .shade = VV_RGBA(0x000000, 0.35f), .hit = VV_HIT_BLOCK, .align = VV_STRETCH,
        .border = t->dark, .outline = t->border,
    };
    VV_PLACE(n, p);
    *made = (VvModal){.box = vivid_node(ui, behind, n), .pad = vv_space(t, p.padding, VV_LG), .shut = s};
    made->body = vv_dialog(ui, made->box, s, (VvHead){p.title, p.no_close, made->pad});
    return true;
}

VividId vivid_modal(Vivid *ui, VividId parent, VividModal p) {
    VvModal made;
    return p.open && vv_modal(ui, parent, p, &made) ? made.body : VV_NONE;
}
