#include "../kit.h"

static bool flip(Vivid *ui, const VividEvent *e, void *context) {
    const VvWire *w = context;
    return e->kind == VV_PRESS && vv_send(ui, w, (VividEvent){.kind = VV_CHANGE, .value = e->value});
}

VividId vivid_toggleswitch(Vivid *ui, VividId parent, VividToggleSwitch p) {
    static const struct { float width, height, thumb; } sizes[] = {{28, 16, 12}, {38, 20, 14}, {46, 24, 18},
        {56, 30, 22}, {72, 36, 28}};
    const VividTheme *t = vivid_theme(ui);
    const unsigned step = vv_step(p.size, VV_SM);
    const float inset = (sizes[step].height - sizes[step].thumb) / 2;
    const VvWire wire = VV_WIRE(VV_KEYED(ui, parent, p, p.label), p);
    const VividColor on = vv_solid(t, p.color), off = t->dark ? t->palette[VV_HUE_DARK][4] :
        t->palette[VV_HUE_GRAY][4];
    const float at = vivid_tween(ui, vivid_subkey(wire.key, "thumb"), p.checked, 0.12f, VV_EASE_OUT);
    VividNode n = {
        .role = VV_TOGGLE, .label = p.label, .flow = VV_ROW, .align = VV_CENTER, .gap = 10, .id = wire.key,
        .focusable = true, .checked = p.checked, .disabled = p.disabled, .fade = p.disabled ? 0.4f : 0,
        .handler = flip, .context = vivid_copy(ui, &wire, sizeof(wire)), .ring = t->primary, .radius = 4,
    };
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    const VividId track = VV_NODE(ui, id, .flow = VV_OVERLAY, .width = sizes[step].width,
        .height = sizes[step].height, .rigid = true, .radius = 99, .fill = vivid_mix(off, on, at));
    VV_NODE(ui, track, .absolute = true,
        .x = inset + at * (sizes[step].width - sizes[step].thumb - 2 * inset), .y = inset,
        .width = sizes[step].thumb, .height = sizes[step].thumb, .radius = 99, .fill = {1, 1, 1, 1});
    if (!p.label && !p.note) return id;
    const VividId words = VV_NODE(ui, id, .gap = 2);
    if (p.label) vivid_node(ui, words, vv_line(t, p.label, t->text_size[1], t->text));
    if (p.note) vivid_node(ui, words, vv_line(t, p.note, t->text_size[0], t->dimmed));
    return id;
}
