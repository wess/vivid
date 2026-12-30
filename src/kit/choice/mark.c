#include "choice.h"

static VividColor choice_rim(const VividTheme *t) {
    return vivid_mix(t->surface, t->text, t->dark ? 0.42f : 0.36f);
}

static void choice_halo(Vivid *ui, VividId part, VividKey key, float side, float radius) {
    if (!vivid_key_focused(ui, key) || !vivid_focus_visible(ui)) return;
    const float reach = 4;
    VV_NODE(ui, part, .absolute = true, .rigid = true, .x = -reach, .y = -reach, .width = side + 2 * reach,
            .height = side + 2 * reach, .radius = radius + reach, .border = 2, .hit = VV_HIT_NONE,
            .outline = vivid_theme(ui)->primary);
}

VividId vv_choice_mark(Vivid *ui, VividId parent, VividNode n, VvMark p) {
    static const float sides[] = {16, 18, 20, 24, 28};
    const VividTheme *t = vivid_theme(ui);
    const float side = sides[vv_step(p.size, VV_SM)], letters = vv_letters(t, p.size, VV_SM);
    const VividColor solid = vv_solid(t, p.color), ink = vv_readable(solid);
    const float on = vivid_tween(ui, vivid_subkey(n.id, "mark"), p.checked || p.mixed, 0.1f, VV_EASE_OUT);
    const float radius = p.round ? side / 2 : t->radius[0] + 2;
    if (p.label) n.label = p.label;
    n.flow = VV_ROW;
    n.align = p.note ? VV_START : VV_CENTER;
    n.gap = 8;
    n.checked = p.checked;
    n.fade = n.disabled ? 0.5f : 0;
    n.no_ring = true;
    const VividId id = vivid_node(ui, parent, n);
    const VividColor rim = !n.disabled && vivid_key_hovered(ui, n.id) ? solid : choice_rim(t);
    const VividId box = VV_NODE(ui, id, .width = side, .height = side, .rigid = true, .radius = radius,
        .align = VV_CENTER, .justify = VV_CENTER, .fill = vivid_mix(t->surface, solid, on),
        .border = on < 1 ? 1.5f : 0, .outline = vivid_mix(rim, solid, on));
    if (p.round && p.checked)
        VV_NODE(ui, box, .width = roundf(side * 0.18f) * 2 * on, .height = roundf(side * 0.18f) * 2 * on,
            .radius = side, .rigid = true, .fill = ink);
    else if (p.checked || p.mixed)
        vv_icon(ui, box, p.mixed ? "minus" : "check", roundf(side * 0.75f), vivid_alpha(ink, on));
    choice_halo(ui, box, n.id, side, radius);
    if (!p.label && !p.note) return id;
    const VividId words = VV_NODE(ui, id, .gap = 2);
    if (p.label) {
        VividNode label = vv_line(t, p.label, letters, t->text);
        label.wrap = true;
        vivid_node(ui, words, label);
    }
    if (p.note) {
        VividNode note = vv_line(t, p.note, t->text_size[0], t->dimmed);
        note.wrap = true;
        vivid_node(ui, words, note);
    }
    return id;
}
