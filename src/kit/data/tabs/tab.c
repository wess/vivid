#include "tabs.h"

VividId vv_tabs_button(Vivid *ui, VividId parent, VividKey key, const char *icon, const char *label,
                       float side, VividNode n) {
    const VividTheme *t = vivid_theme(ui);
    n.id = key;
    n.role = VV_BUTTON;
    n.label = label;
    n.focusable = true;
    n.width = n.height = side;
    n.rigid = true;
    n.align = n.justify = VV_CENTER;
    n.radius = 4;
    n.ring = t->primary;
    if (vivid_key_hovered(ui, key)) n.fill = vivid_alpha(t->text, 0.1f);
    const VividId id = vivid_node(ui, parent, n);
    vv_icon(ui, id, icon, roundf(side * 0.66f), t->dimmed);
    return id;
}

static bool close(Vivid *ui, const VividEvent *e, void *context) {
    if (e->kind == VV_PRESS) vv_tabs_send(ui, context, VV_DISMISS, (size_t)e->index, 0);
    return e->kind == VV_PRESS;
}

void vv_tabs_tab(Vivid *ui, VividId parent, const VvTabs *s, const VividTab *from, VvTabLook look) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = s->tabs[look.at];
    const float size = look.size;
    const bool on = s->active == (int64_t)look.at, disabled = look.disabled || from->disabled,
        lit = !disabled && vivid_key_hovered(ui, key);
    const bool closes = s->closes && !from->fixed && !disabled;
    VividNode n = {.id = key, .role = VV_TAB_ITEM, .label = from->label, .align = VV_STRETCH,
        .justify = VV_CENTER, .rigid = true, .max_width = 240, .ring = t->primary, .checked = on,
        .outline = t->border, .borders = {.right = 1}, .fill = on ? t->surface : lit ? vivid_alpha(t->text,
        0.05f) : (VividColor){0}, .focusable = true, .tab_index = look.stop ? 0 : -1, .disabled = disabled,
        .fade = disabled ? 0.45f : look.dragged ? 0.5f : 0, .handler = look.handler,
        .context = (void *)(uintptr_t)look.context, .index = (int64_t)look.at};
    if (from->label && strlen(from->label) > 24) n.tooltip = from->label;
    if (s->kind && !disabled) { n.drag = s->kind; n.drag_data = look.drag_data; }
    const VividId box = vivid_node(ui, parent, n);
    if (box == VV_NONE) return;
    const VividId id = VV_NODE(ui, box, .flow = VV_ROW, .align = VV_CENTER, .gap = 6,
        .pad = {0, closes || from->modified ? 6 : 12, 0, 12});
    if (!vv_unset(from->dot))
        VV_NODE(ui, id, .width = 6, .height = 6, .radius = 3, .rigid = true,
            .fill = vivid_tone(ui, from->dot));
    vv_icon(ui, id, from->icon, size + 1, on ? look.ink : t->dimmed);
    VividNode text = vv_line(t, from->label, size, on ? t->text : t->dimmed);
    text.ellipsis = true;
    vivid_node(ui, id, text);
    if (on)
        VV_NODE(ui, box, .absolute = true, .height = 2, .width_fraction = 1,
            .fill = look.line, .hit = VV_HIT_NONE);
    if (!closes && !from->modified) return;
    const VividId slot = VV_NODE(ui, id, .width = 18, .height = 18, .rigid = true,
        .align = VV_CENTER, .justify = VV_CENTER);
    if (from->modified && !(closes && lit))
        VV_NODE(ui, slot, .width = 7, .height = 7, .radius = 4, .fill = t->dimmed);
    else if (closes && (lit || on))
        vv_tabs_button(ui, slot, vivid_subkey(key, "close"), "x",
            from->label ? vivid_format(ui, "Close %s", from->label) : "Close", 18,
            (VividNode){.handler = close, .context = (void *)(uintptr_t)s, .index = (int64_t)look.at,
            .tab_index = VV_KEEP_FOCUS, .no_ring = true});
}
