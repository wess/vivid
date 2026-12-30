#include "combo.h"

enum { LATER = VV_NO_OPTION - 1 };

static const char *query(Vivid *ui, const VvComboBox *c) {
    const char *text = vivid_editor_text(c->editor);
    while (*text == ' ') text++;
    size_t bytes = strlen(text);
    while (bytes && text[bytes - 1] == ' ') bytes--;
    const char *copy = vv_string(&ui->arena, text, bytes);
    return copy ? copy : "";
}

void vv_combo_match(Vivid *ui, VvComboBox *c, VvCombo *s, bool restart) {
    VvPicks *p = &c->picks;
    VvList *l = &s->list;
    if (restart && !p->all) { l->at = LATER; return; }
    const char *text = query(ui, c);
    vv_picks_match(ui, p, text, 0);
    if (restart) {
        l->at = *text || c->multiple ? -1 : vv_picks_find(p, c->selected);
        if (l->at < 0) l->at = vv_picks_first(p);
        l->scroll = true;
    }
    if (c->create && *text && p->all) {
        bool there = false;
        for (size_t i = 0; i < p->count && !there; ++i) there = vv_same_words(p->shown[i].label, text);
        if (!there) {
            p->shown[p->count++] = (VvPick){vivid_format(ui, "Create \"%s\"", text), VV_NO_OPTION, false};
            if (restart && l->at < 0) l->at = (int64_t)p->count - 1;
        }
    }
    if (l->at >= (int64_t)p->count) l->at = vv_picks_first(p);
}

static void open(Vivid *ui, VvComboBox *c, VvCombo *s) {
    if (s->list.open) return;
    s->list.open = true;
    vv_combo_match(ui, c, s, true);
    ui->dirty = true;
}

static void reset(VvComboBox *c) { if (vivid_editor_length(c->editor)) vivid_editor_set(c->editor, ""); }

static void send(Vivid *ui, const VvComboBox *c, int64_t index, const char *text, bool in) {
    VvWire wire = c->wire;
    VividChoices set = c->chosen;
    wire.index = index;
    vv_send(ui, &wire, (VividEvent){.kind = VV_CHANGE, .text = text, .value = in,
        .data = c->multiple ? &set : NULL});
    ui->dirty = true;
}

static void put(Vivid *ui, VvComboBox *c, int64_t index, const char *label, bool in) {
    c->chosen = vv_set_put(ui, c->chosen, index, in);
    send(ui, c, index, label, in);
}

static void lose(Vivid *ui, VvComboBox *c, int64_t at) {
    if (at < 0 || (size_t)at >= c->chips) return;
    const char *label = c->names[at];
    c->chips--;
    memmove(c->names + at, c->names + at + 1, (c->chips - (size_t)at) * sizeof(*c->names));
    put(ui, c, c->chosen.items[at], label, false);
}

static bool choose(Vivid *ui, VvComboBox *c, VvCombo *s, int64_t at) {
    if (at < 0 || (size_t)at >= c->picks.count || c->picks.shown[at].disabled) return true;
    const VvPick pick = c->picks.shown[at];
    s->list.open = c->multiple;
    s->chip = -1;
    ui->dirty = true;
    if (pick.index < 0) {
        const char *text = query(ui, c);
        VvWire wire = c->wire;
        wire.index = VV_NO_OPTION;
        reset(c);
        s->list.at = LATER;
        vv_send(ui, &wire, (VividEvent){.kind = VV_SUBMIT, .text = text});
        return true;
    }
    if (c->multiple) {
        vivid_editor_select(c->editor, 0, vivid_editor_length(c->editor));
        s->list.at = at;
        put(ui, c, pick.index, pick.label, !vv_set_has(&c->chosen, pick.index));
        return true;
    }
    reset(c);
    if (pick.index == c->selected) return true;
    c->selected = pick.index;
    send(ui, c, pick.index, pick.label, true);
    return true;
}

static bool clear(Vivid *ui, VvComboBox *c) {
    c->chosen.count = c->chips = 0;
    c->selected = VV_NO_OPTION;
    send(ui, c, VV_NO_OPTION, "", false);
    return true;
}

static bool key(Vivid *ui, VvComboBox *c, VvCombo *s, const VividEvent *e) {
    int64_t drop = -1;
    if (c->multiple && vv_chip_key(c->editor, e, (int64_t)c->chips, &s->chip, &drop)) {
        lose(ui, c, drop);
        return ui->dirty = true;
    }
    if (e->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER)) return false;
    const bool some = c->clearable && !c->multiple && c->selected >= 0;
    if (e->keyboard == VV_BACKSPACE && some && !vivid_editor_length(c->editor)) return clear(ui, c);
    if (!s->list.open) {
        if (e->keyboard != VV_DOWN && e->keyboard != VV_UP) return false;
        open(ui, c, s);
        return true;
    }
    if (vv_popup_key(ui, &s->list, e, &c->picks)) return true;
    switch (e->keyboard) {
        case VV_ESCAPE: s->list.open = false; reset(c); return true;
        case VV_ENTER: return choose(ui, c, s, s->list.at);
        case VV_UP: case VV_DOWN: return true;
        default: return false;
    }
}

bool vv_combo_keys(Vivid *ui, const VividEvent *e, void *context) {
    VvComboBox *c = context;
    VvCombo *s = vv_combo(ui, c->wire.key);
    if (!s) return false;
    switch (e->kind) {
        case VV_KEY_DOWN: return key(ui, c, s, e) || (c->wire.on && c->wire.on(ui, e, c->wire.context));
        case VV_TEXT_INPUT: s->chip = -1; return false;
        case VV_CHANGE:
            s->list.open = true;
            vv_combo_match(ui, c, s, true);
            return true;
        case VV_POINTER_DOWN: if (e->button == VV_PRIMARY) open(ui, c, s); return false;
        case VV_FOCUS: {
            VvWire wire = c->wire;
            if (e->value <= 0 && vv_editmenu_shown(ui, wire.key)) return false;
            if (e->value <= 0) { s->list.open = false; s->chip = -1; reset(c); }
            if (!c->multiple) wire.index = c->selected;
            vv_told(ui, &wire, *e, "");
            return false;
        }
        default: return false;
    }
}

bool vv_combo_press(Vivid *ui, const VividEvent *e, void *context) {
    VvComboBox *c = context;
    VvCombo *s = vv_combo(ui, c->wire.key);
    const bool taken = vv_box_press(ui, e, c->wire.key);
    if (!s || e->kind != VV_POINTER_DOWN || e->button != VV_PRIMARY || !vv_box_plain(ui, e, c->wire.key))
        return taken;
    open(ui, c, s);
    return true;
}

bool vv_combo_panel(Vivid *ui, const VividEvent *e, void *context) {
    const VvComboBox *c = context;
    VvCombo *s = vv_combo(ui, c->wire.key);
    if (!s || (e->kind != VV_OUTSIDE && e->kind != VV_DISMISS)) return false;
    if (e->kind == VV_OUTSIDE && vivid_key_hovered(ui, vv_frame_key(c->wire.key))) return false;
    s->list.open = false;
    return true;
}

bool vv_combo_pick(Vivid *ui, const VividEvent *e, void *context) {
    VvComboBox *c = context;
    VvCombo *s = vv_combo(ui, c->wire.key);
    return s && e->kind == VV_PRESS && choose(ui, c, s, e->index);
}

bool vv_combo_drop(Vivid *ui, const VividEvent *e, void *context) {
    VvComboBox *c = context;
    if (e->kind != VV_PRESS) return false;
    lose(ui, c, e->index);
    return true;
}

bool vv_combo_clear(Vivid *ui, const VividEvent *e, void *context) {
    VvComboBox *c = context;
    if (e->kind != VV_PRESS) return false;
    reset(c);
    return clear(ui, c);
}

bool vv_combo_toggle(Vivid *ui, const VividEvent *e, void *context) {
    VvComboBox *c = context;
    VvCombo *s = vv_combo(ui, c->wire.key);
    if (!s || e->kind != VV_PRESS) return false;
    vv_focus(ui, vv_lookup(ui, c->wire.key), false);
    if (s->list.open) s->list.open = false;
    else open(ui, c, s);
    return ui->dirty = true;
}
