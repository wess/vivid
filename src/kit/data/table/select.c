#include "table.h"

static bool range(VividRows *rows, const VvOrder *order, size_t a, size_t b) {
    const size_t first = a < b ? a : b, count = (a < b ? b : a) - first + 1;
    if (!order->listed) {
        rows->count = 0;
        return vivid_rows_set(rows, first, first + count, true);
    }
    size_t *items = malloc(count * sizeof(*items));
    if (!items) return false;
    memcpy(items, order->items + first, count * sizeof(*items));
    const bool done = vv_rows_assign(rows, items, count);
    free(items);
    return done;
}

static void tell(Vivid *ui, const VvTable *t, size_t row) {
    VvWire wire = t->wire;
    wire.index = (int64_t)row;
    vv_send(ui, &wire, (VividEvent){.kind = VV_CHANGE, .data = t->selection});
}

static bool table_select(Vivid *ui, const VvTable *t, VvTableState *s, size_t shown,
                         unsigned modifiers, bool toggle) {
    if (shown >= s->order.count) return false;
    VividRows *rows = t->selection;
    const size_t row = vv_order_at(&s->order, shown);
    const bool many = t->select == VV_SELECT_MANY, had = vivid_rows_has(rows, row);
    s->cursor = row;
    ui->dirty = true;
    if (t->select == VV_SELECT_NONE) return false;
    if (many && (modifiers & VV_SHIFT)) {
        size_t anchor = s->anchor == SIZE_MAX ? SIZE_MAX : vv_order_find(&s->order, s->anchor);
        if (anchor == SIZE_MAX) { anchor = shown; s->anchor = row; }
        range(rows, &s->order, anchor, shown);
    } else if (toggle && (many || had)) {
        vivid_rows_set(rows, row, row + 1, !had);
        s->anchor = row;
    } else {
        s->anchor = row;
        if (had && rows->count == 1 && rows->ranges[0].end - rows->ranges[0].first == 1) return false;
        rows->count = 0;
        vivid_rows_set(rows, row, row + 1, true);
    }
    tell(ui, t, row);
    return true;
}

static void clear(Vivid *ui, const VvTable *t, VvTableState *s) {
    t->selection->count = 0;
    s->anchor = SIZE_MAX;
    tell(ui, t, s->cursor == SIZE_MAX ? 0 : s->cursor);
}

static void show(Vivid *ui, const VvTable *t, const VvTableState *s) {
    if (s->cursor == SIZE_MAX) return;
    const size_t shown = vv_order_find(&s->order, s->cursor);
    if (shown == SIZE_MAX) return;
    vv_roll_show(ui, t->wire.key, shown, VV_SHOW_NEAREST);
    vivid_reveal(ui, vivid_indexkey(vivid_subkey(vivid_subkey(t->wire.key, "rows"), "row"), s->cursor));
}

static bool go(Vivid *ui, const VvTable *t, VvTableState *s, size_t shown, unsigned modifiers) {
    if ((modifiers & VV_CONTROL) && !(modifiers & VV_SHIFT)) {
        s->cursor = vv_order_at(&s->order, shown);
        ui->dirty = true;
    }
    else table_select(ui, t, s, shown, modifiers, false);
    s->header = 0;
    show(ui, t, s);
    return true;
}

static bool step(Vivid *ui, const VvTable *t, VvTableState *s, bool back, size_t by, unsigned modifiers) {
    const size_t last = s->order.count - 1;
    if (!s->order.count) return false;
    size_t at = s->cursor == SIZE_MAX ? SIZE_MAX : vv_order_find(&s->order, s->cursor);
    if (at == SIZE_MAX) at = back ? last : 0;
    else if (back) at -= by < at ? by : at;
    else at += by < last - at ? by : last - at;
    return go(ui, t, s, at, modifiers);
}

static bool activate(Vivid *ui, const VvTable *t, VvTableState *s) {
    if (s->header) { vv_table_sort(ui, t, s, s->header - 1); return true; }
    size_t row = s->cursor;
    if (row == SIZE_MAX && (vivid_rows_count(t->selection) != 1 || !vivid_rows_next(t->selection, 0, &row)))
        return false;
    VvWire wire = t->wire;
    wire.index = (int64_t)row;
    vv_send(ui, &wire, (VividEvent){.kind = VV_SUBMIT});
    return true;
}

static bool along(Vivid *ui, const VvTable *t, VvTableState *s, int by, unsigned modifiers) {
    if ((modifiers & VV_SHIFT) && s->header) {
        const size_t c = s->header - 1;
        VividRect r;
        if (t->columns[c].fixed || !vivid_rect(ui, vivid_indexkey(vivid_subkey(t->wire.key, "head"), c), &r))
            return true;
        vv_table_resize(ui, t, s, c, r.w + (float)by * 16);
        return true;
    }
    if (by < 0 ? s->header == 0 : s->header >= t->column_count) return false;
    s->header = by < 0 ? s->header - 1 : s->header + 1;
    if (s->header) vivid_reveal(ui, vivid_indexkey(vivid_subkey(t->wire.key, "head"), s->header - 1));
    ui->dirty = true;
    return true;
}

static bool pressed(Vivid *ui, const VvTable *t, VvTableState *s, const VividEvent *e) {
    const unsigned m = e->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER);
    if (e->keyboard == 'a' && m == VV_COMMAND && t->select == VV_SELECT_MANY) {
        if (!s->order.count) return true;
        range(t->selection, &s->order, 0, s->order.count - 1);
        tell(ui, t, s->cursor == SIZE_MAX ? 0 : s->cursor);
        return true;
    }
    if (m & (VV_ALT | VV_SUPER)) return false;
    const VvRollState *roll = vv_roll_state(ui, t->wire.key);
    const size_t page = roll && roll->shown > 2 ? roll->shown - 1 : 10;
    switch (e->keyboard) {
        case VV_UP: return step(ui, t, s, true, 1, m);
        case VV_DOWN: return step(ui, t, s, false, 1, m);
        case VV_PAGE_UP: return step(ui, t, s, true, page, m);
        case VV_PAGE_DOWN: return step(ui, t, s, false, page, m);
        case VV_HOME: return s->order.count && go(ui, t, s, 0, m);
        case VV_END: return s->order.count && go(ui, t, s, s->order.count - 1, m);
        case VV_LEFT: return along(ui, t, s, -1, m);
        case VV_RIGHT: return along(ui, t, s, 1, m);
        case VV_ENTER: return activate(ui, t, s);
        case VV_SPACE:
            if (s->cursor == SIZE_MAX || t->select == VV_SELECT_NONE) return false;
            table_select(ui, t, s, vv_order_find(&s->order, s->cursor), 0, true);
            return true;
        case VV_ESCAPE:
            if (s->header) { s->header = 0; ui->dirty = true; return true; }
            if (!t->selection->count) return false;
            clear(ui, t, s);
            return true;
        default: return false;
    }
}

bool vv_table_event(Vivid *ui, const VividEvent *e, void *context) {
    const VvTable *t = context;
    VvTableState *s = vv_table_state(ui, t->wire.key);
    if (!s) return false;
    const bool own = !e->target || e->target == e->key;
    if (e->kind == VV_PRESS) return true;
    if (e->kind == VV_KEY_DOWN) return own && pressed(ui, t, s, e);
    if (e->kind != VV_MENU || !own || s->cursor == SIZE_MAX) return false;
    VvWire wire = t->wire;
    wire.index = (int64_t)s->cursor;
    return vv_send(ui, &wire, (VividEvent){.kind = VV_MENU, .x = e->x, .y = e->y});
}

bool vv_table_row(Vivid *ui, const VividEvent *e, void *context) {
    const VvTable *t = context;
    VvTableState *s = vv_table_state(ui, t->wire.key);
    if (!s || e->index < 0 || (size_t)e->index >= s->order.count) return false;
    const size_t shown = (size_t)e->index, row = vv_order_at(&s->order, shown);
    VvWire wire = t->wire;
    wire.index = (int64_t)row;
    if (e->kind == VV_MENU)
        return vv_send(ui, &wire, (VividEvent){.kind = VV_MENU, .x = e->x, .y = e->y,
            .modifiers = e->modifiers});
    if (e->kind != VV_POINTER_DOWN) return false;
    s->header = 0;
    if (e->button == VV_SECONDARY) {
        if (!vivid_rows_has(t->selection, row)) table_select(ui, t, s, shown, 0, false);
        return false;
    }
    if (e->button != VV_PRIMARY) return false;
    if (e->clicks == 2 && !(e->modifiers & (VV_SHIFT | VV_COMMAND)))
        vv_send(ui, &wire, (VividEvent){.kind = VV_SUBMIT, .x = e->x, .y = e->y});
    else if (e->clicks < 2 || (e->modifiers & (VV_SHIFT | VV_COMMAND)))
        table_select(ui, t, s, shown, e->modifiers, (e->modifiers & (VV_CONTROL | VV_SUPER)) != 0);
    return true;
}
