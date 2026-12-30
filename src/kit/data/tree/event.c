#include "tree.h"

static bool tell(Vivid *ui, const VvTree *t, const VvTreeState *s, size_t row, VividEvent e) {
    VvWire wire = t->wire;
    wire.index = (int64_t)s->rows[row].id;
    e.text = s->text + s->rows[row].label;
    return vv_send(ui, &wire, e);
}

static void show(Vivid *ui, const VvTree *t, const VvTreeState *s, size_t row) {
    if (t->scrolls) vv_roll_show(ui, t->wire.key, row, VV_SHOW_NEAREST);
    else vivid_reveal(ui, vivid_indexkey(vivid_subkey(t->wire.key, "line"), s->rows[row].id));
}

static bool tree_toggle(Vivid *ui, const VvTree *t, VvTreeState *s, size_t row) {
    const VvTreeRow *r = &s->rows[row];
    if (!r->branch || r->disabled) return false;
    const bool open = !vv_tree_open(t, r->id);
    if (!vivid_keys_set(t->open, r->id, open != t->expanded)) return false;
    ui->dirty = true;
    tell(ui, t, s, row, (VividEvent){.kind = VV_PRESS, .value = open});
    return true;
}

static void select(Vivid *ui, const VvTree *t, const VvTreeState *s, size_t row) {
    show(ui, t, s, row);
    if (s->rows[row].id != t->selected) tell(ui, t, s, row, (VividEvent){.kind = VV_CHANGE});
}

static size_t usable(const VvTreeState *s, size_t from, bool back) {
    for (size_t i = from; i < s->count; i = back ? i - 1 : i + 1) if (!s->rows[i].disabled) return i;
    return SIZE_MAX;
}

static bool move(Vivid *ui, const VvTree *t, const VvTreeState *s, size_t at, VividKeyboardKey key) {
    const VvRollState *roll = vv_roll_state(ui, t->wire.key);
    const size_t last = s->count - 1, page = roll && roll->shown > 2 ? roll->shown - 1 : 10;
    size_t to = SIZE_MAX;
    const bool none = at == SIZE_MAX;
    switch (key) {
        case VV_UP: to = none ? usable(s, last, true) : at ? usable(s, at - 1, true) : at; break;
        case VV_DOWN: to = none ? usable(s, 0, false) : usable(s, at + 1, false); break;
        case VV_PAGE_UP: to = none || at <= page ? usable(s, 0, false) : usable(s, at - page, true); break;
        case VV_PAGE_DOWN:
            to = none ? usable(s, 0, false) : last - at <= page ? usable(s, last, true) :
                usable(s, at + page, false);
        break;
        case VV_HOME: to = usable(s, 0, false); break;
        case VV_END: to = usable(s, last, true); break;
        default: return false;
    }
    if (to != SIZE_MAX) select(ui, t, s, to);
    return true;
}

static bool label_of(const void *rows, size_t i, const char **label) {
    const VvTreeState *s = rows;
    *label = s->text + s->rows[i].label;
    return !s->rows[i].disabled;
}

static bool find(Vivid *ui, const VvTree *t, VvTreeState *s, size_t at, const VividEvent *e) {
    s->typing.at = at == SIZE_MAX ? -1 : (int64_t)at;
    if (!vv_list_key(ui, &s->typing, e, s, s->count, label_of)) return false;
    if (s->typing.at >= 0) select(ui, t, s, (size_t)s->typing.at);
    return true;
}

bool vv_tree_event(Vivid *ui, const VividEvent *e, void *context) {
    const VvTree *t = context;
    VvTreeState *s = vv_tree_state(ui, t->wire.key);
    if (e->kind == VV_PRESS) return true;
    if (!s || !s->count || (e->target && e->target != e->key)) return false;
    const size_t at = vv_tree_find(s, t->selected);
    if (e->kind == VV_TEXT_INPUT) return find(ui, t, s, at, e);
    if (e->kind == VV_MENU && at != SIZE_MAX)
        return tell(ui, t, s, at, (VividEvent){.kind = VV_MENU, .x = e->x, .y = e->y});
    if (e->kind != VV_KEY_DOWN || (e->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER))) return false;
    if (at == SIZE_MAX) return move(ui, t, s, at, e->keyboard);
    const VvTreeRow *r = &s->rows[at];
    switch (e->keyboard) {
        case VV_RIGHT:
            if (r->branch && !r->open) tree_toggle(ui, t, s, at);
            else if (r->open && at + 1 < s->count && s->rows[at + 1].up == at) move(ui, t, s, at, VV_DOWN);
            return true;
        case VV_LEFT:
            if (r->open) tree_toggle(ui, t, s, at);
            else if (r->up != SIZE_MAX) select(ui, t, s, r->up);
            return true;
        case VV_ENTER: tell(ui, t, s, at, (VividEvent){.kind = VV_SUBMIT}); return true;
        case VV_SPACE: return tree_toggle(ui, t, s, at);
        default: return move(ui, t, s, at, e->keyboard);
    }
}

bool vv_tree_row(Vivid *ui, const VividEvent *e, void *context) {
    const VvTree *t = context;
    VvTreeState *s = vv_tree_state(ui, t->wire.key);
    if (!s || e->index < 0 || (size_t)e->index >= s->count) return false;
    const size_t at = (size_t)e->index;
    if (e->kind == VV_MENU)
        return tell(ui, t, s, at, (VividEvent){.kind = VV_MENU, .x = e->x, .y = e->y,
            .modifiers = e->modifiers});
    if (e->kind != VV_POINTER_DOWN || s->rows[at].disabled) return false;
    if (e->button == VV_SECONDARY) { select(ui, t, s, at); return false; }
    if (e->button != VV_PRIMARY) return false;
    if (e->clicks == 2) {
        tell(ui, t, s, at, (VividEvent){.kind = VV_SUBMIT, .x = e->x, .y = e->y});
        return true;
    }
    select(ui, t, s, at);
    tree_toggle(ui, t, s, at);
    return true;
}

bool vv_tree_chevron(Vivid *ui, const VividEvent *e, void *context) {
    const VvTree *t = context;
    VvTreeState *s = vv_tree_state(ui, t->wire.key);
    if (e->kind != VV_POINTER_DOWN || e->button != VV_PRIMARY || !s || e->index < 0 ||
            (size_t)e->index >= s->count) return false;
    tree_toggle(ui, t, s, (size_t)e->index);
    return true;
}
