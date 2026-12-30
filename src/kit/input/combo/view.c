#include "combo.h"

VvCombo *vv_combo(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "list"), sizeof(VvCombo), NULL);
}

static VividKey chip(VividKey key, size_t i) { return vivid_indexkey(vivid_subkey(key, "chip"), i); }

static void chips(Vivid *ui, VividId area, VvComboBox *c, const VividCombobox *p, int64_t at, float height) {
    const VividTheme *t = vivid_theme(ui);
    for (size_t i = 0; i < c->chips; ++i)
        vv_chip(ui, area, chip(c->wire.key, i), (VvChip){.label = c->names[i], .current = at == (int64_t)i,
            .fixed = p->disabled, .field = height}, vv_combo_drop, c, (int64_t)i);
    if (c->chosen.count > c->chips)
        vivid_node(ui, area, vv_line(t, vivid_format(ui, "+%zu more", c->chosen.count - c->chips),
            t->text_size[0], t->dimmed));
}

static bool checked(const void *context, int64_t index) {
    const VvComboBox *c = context;
    return c->multiple ? vv_set_has(&c->chosen, index) : index == c->selected;
}

static void buttons(Vivid *ui, VividId frame, VvComboBox *c, const VividCombobox *p, float side,
                    float glyph, bool any) {
    const VividKey key = c->wire.key;
    if (p->clearable && any && !p->disabled)
        vv_tool(ui, frame, vivid_subkey(key, "clear"), (VvTool){.icon = "x", .label = "Clear", .side = side,
            .glyph = glyph}, vv_combo_clear, c);
    vv_tool(ui, frame, vivid_subkey(key, "toggle"), (VvTool){.icon = "chevrons-up-down",
        .label = "Show options", .side = side, .glyph = glyph, .plain = true, .disabled = p->disabled,
        .margin = {0, 5, 0, 2}}, vv_combo_toggle, c);
}

VividId vivid_combobox(Vivid *ui, VividId parent, VividCombobox p) {
    const VividTheme *t = vivid_theme(ui);
    const VvMetrics m = vv_metrics(p.size);
    const float pad = m.pad - 6;
    const VvWire wire = VV_WIRE(VV_KEYED(ui, parent, p, p.label ? p.label : p.placeholder), p);
    VvCombo *s = vv_combo(ui, wire.key);
    if (!p.options) p.count = 0;
    VvComboBox *c = vivid_copy(ui, &(VvComboBox){.wire = wire, .multiple = p.multiple, .create = p.create,
        .clearable = p.clearable, .selected = !p.multiple && p.selected >= 0 &&
        (uint64_t)p.selected < p.count ? p.selected : VV_NO_OPTION}, sizeof(*c));
    if (!s || !c) return VV_NONE;
    if (p.multiple) c->chosen = vv_set(ui, p.chosen, p.chosen_count, p.count);
    c->chips = p.shown ? p.shown : 100;
    if (c->chips > c->chosen.count) c->chips = c->chosen.count;
    if (c->chips && !(c->names = vv_alloc(&ui->arena, c->chips * sizeof(*c->names)))) return VV_NONE;
    for (size_t i = 0; i < c->chips; ++i) {
        const char *label = p.options[c->chosen.items[i]].label;
        if (!(c->names[i] = vivid_format(ui, "%s", label ? label : ""))) return VV_NONE;
    }
    const bool focused = !p.disabled && vv_box_focused(ui, wire.key);
    if (!focused) { s->list.open = false; s->chip = -1; }
    VividNode box = {.fade = p.disabled ? 0.4f : 0, .disabled = p.disabled};
    VV_PLACE_INPUT(box, p);
    const VividId inner = vv_field(ui, parent, box, VV_FIELD_OF(p));
    VividNode f = vv_box_frame(ui, wire.key, p.error, p.disabled, p.size, p.radius);
    f.handler = vv_combo_press;
    f.context = c;
    if (p.multiple) {
        f.radius = fminf(f.radius, f.height / 2);
        f.min_height = f.height;
        f.height = 0;
    }
    const VividId frame = vivid_node(ui, inner, f);
    const bool any = p.multiple ? c->chosen.count > 0 : c->selected >= 0;
    const VividOption *picked = c->selected >= 0 ? &p.options[c->selected] : NULL;
    const char *icon = picked && picked->icon ? picked->icon : p.icon;
    if (icon) {
        const VividId slot = VV_NODE(ui, frame, .pad = {0, 0, 0, pad}, .rigid = true);
        vv_icon(ui, slot, icon, m.text + 2, t->dimmed);
    }
    const float edge = icon ? 8 : pad;
    VividId area = frame;
    if (p.multiple) {
        const float left = c->chips ? 6 : edge;
        area = VV_NODE(ui, frame, .flow = VV_ROW, .wrap = true, .align = VV_CENTER, .gap = 6,
            .width = VV_FLEX(1), .pad = {5, 4, 5, left});
        chips(ui, area, c, &p, s->chip, m.height);
    }
    const VividId slot = VV_NODE(ui, area, .flow = VV_OVERLAY, .width = VV_FLEX(1),
                                 .min_width = p.multiple ? vv_box_least(ui, wire.key, m.text) : 0,
                                 .height = p.multiple ? m.height - 14 : VV_FILL);
    c->editor = vv_box(ui, slot, &(VvWire){.key = wire.key, .index = wire.index, .disabled = wire.disabled},
        (VvBox){.first = vv_combo_keys, .context = c, .entry = {.label = VV_NAME(p), .text = m.text,
        .pad = p.multiple ? 0 : edge, .placeholder = any ? NULL : p.placeholder ? p.placeholder : "Search…",
        .autofocus = p.autofocus}});
    if (!c->editor) return inner;
    if (picked && !vivid_editor_length(c->editor)) {
        const VividId line = VV_NODE(ui, slot, .flow = VV_ROW, .align = VV_CENTER, .height = VV_FILL,
            .width = VV_FILL, .pad = {0, edge, 0, edge}, .hit = VV_HIT_NONE);
        VividNode label = vv_line(t, picked->label, m.text, focused ? t->dimmed : t->text);
        label.width = VV_FLEX(1);
        label.ellipsis = true;
        vivid_node(ui, line, label);
    }
    buttons(ui, frame, c, &p, m.height - 12, m.text, any);
    if (!focused) return inner;
    c->picks = vv_picks(ui, p.options, p.count);
    vv_combo_match(ui, c, s, s->list.at < VV_NO_OPTION);
    if (s->list.open)
        vv_popup(ui, inner, (VvPopup){.key = wire.key, .anchor = vv_frame_key(wire.key), .options = p.options,
            .picks = &c->picks, .list = &s->list, .size = p.size, .empty = p.empty ? p.empty : "No matches",
            .checked = checked, .panel = vv_combo_panel, .pick = vv_combo_pick, .context = c});
    return inner;
}
