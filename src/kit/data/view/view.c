#include "../data.h"

typedef struct {
    VvOrder order;
} Kept;
typedef struct { VvWire wire; int64_t selected; unsigned columns; bool scrolls; } Pick;
typedef struct {
    const VividDataView *p;
    const VividTheme *theme;
    const Kept *kept;
    const Pick *pick;
    VividKey key;
    unsigned columns;
    float gap;
} Items;

static void drop(void *state) { vv_order_free(&((Kept *)state)->order); }

static Kept *kept(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "dataview"), sizeof(Kept), drop);
}

static bool keep(const void *how, size_t row) {
    const VividDataView *p = how;
    return p->filter(row, p->data);
}

static int compare(const void *how, size_t a, size_t b) {
    const VividDataView *p = how;
    return p->compare(a, b, p->data);
}

static VividKey item_key(VividKey key, size_t item) {
    return vivid_indexkey(vivid_subkey(key, "item"), item);
}

static void tell(Vivid *ui, const VvWire *w, VividEventKind kind, size_t item) {
    VvWire wire = *w;
    wire.index = (int64_t)item;
    vv_send(ui, &wire, (VividEvent){.kind = kind});
}

static bool move(Vivid *ui, const Pick *p, Kept *k, VividKeyboardKey key) {
    const size_t count = k->order.count, across = p->columns;
    if (!count) return false;
    size_t at = p->selected < 0 ? SIZE_MAX : vv_order_find(&k->order, (size_t)p->selected);
    const bool none = at == SIZE_MAX;
    switch (key) {
        case VV_LEFT: if (across < 2) return false; at = none ? 0 : at ? at - 1 : 0; break;
        case VV_RIGHT: if (across < 2) return false; at = none ? 0 : at + 1 < count ? at + 1 : at; break;
        case VV_UP: at = none ? count - 1 : at >= across ? at - across : at; break;
        case VV_DOWN:
            at = none ? 0 : at + across < count ? at + across : at / across < (count - 1) /
                across ? count - 1 : at;
        break;
        case VV_HOME: at = 0; break;
        case VV_END: at = count - 1; break;
        default: return false;
    }
    const size_t item = vv_order_at(&k->order, at);
    if (p->scrolls) vv_roll_show(ui, p->wire.key, at / across, VV_SHOW_NEAREST);
    else vivid_reveal(ui, item_key(p->wire.key, item));
    if ((int64_t)item != p->selected) tell(ui, &p->wire, VV_CHANGE, item);
    return true;
}

static bool keys(Vivid *ui, const VividEvent *e, void *context) {
    const Pick *p = context;
    Kept *k = kept(ui, p->wire.key);
    if (e->kind == VV_PRESS) return true;
    if (!k || e->kind != VV_KEY_DOWN || (e->target && e->target != e->key) ||
        (e->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER))) return false;
    if (e->keyboard != VV_ENTER) return move(ui, p, k, e->keyboard);
    if (p->selected < 0) return false;
    tell(ui, &p->wire, VV_SUBMIT, (size_t)p->selected);
    return true;
}

static bool pick(Vivid *ui, const VividEvent *e, void *context) {
    const Pick *p = context;
    if (e->kind != VV_POINTER_DOWN || e->button != VV_PRIMARY) return false;
    if (e->clicks == 2) tell(ui, &p->wire, VV_SUBMIT, (size_t)e->index);
    else if (e->index != p->selected) tell(ui, &p->wire, VV_CHANGE, (size_t)e->index);
    return true;
}

static void item(Vivid *ui, VividId parent, const Items *s, size_t at) {
    const VividTheme *t = s->theme;
    const VividKey key = item_key(s->key, at);
    VividNode n = {.id = key, .role = VV_LIST_ITEM, .align = VV_STRETCH, .index = (int64_t)at};
    if (s->columns > 1) n.width = VV_FLEX(1);
    if (s->p->selectable) {
        n.checked = s->p->selected == (int64_t)at;
        n.pad = (VividEdges){8, 10, 8, 10};
        n.radius = vv_corner(t, VV_SCALE_AUTO);
        n.handler = pick;
        n.context = (void *)(uintptr_t)s->pick;
        if (n.checked) n.fill = vv_soft(t, VV_ACCENT);
        else if (!s->p->disabled && vivid_key_hovered(ui, key)) n.fill = t->hover;
    }
    const VividId id = vivid_node(ui, parent, n);
    if (id != VV_NONE) s->p->item(ui, id, at, s->p->data);
}

static void row(Vivid *ui, VividId parent, size_t index, void *data) {
    const Items *s = data;
    if (s->columns < 2) { item(ui, parent, s, vv_order_at(&s->kept->order, index)); return; }
    const VividId line = VV_NODE(ui, parent, .flow = VV_ROW, .align = VV_STRETCH, .gap = s->gap);
    for (size_t c = 0; c < s->columns && line != VV_NONE; ++c) {
        const size_t at = index * s->columns + c;
        if (at < s->kept->order.count) item(ui, line, s, vv_order_at(&s->kept->order, at));
        else VV_NODE(ui, line, .width = VV_FLEX(1));
    }
}

VividId vivid_dataview(Vivid *ui, VividId parent, VividDataView p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "dataview");
    Kept *k = kept(ui, key);
    if (!k) return VV_NONE;
    if (!p.item) p.count = 0;
    vv_order(&k->order, (VvOrderBy){.count = p.count, .sort = p.compare ? 1 : 0, .revision = p.revision,
                                    .keep = p.filter ? keep : NULL, .compare = compare, .how = &p});
    const unsigned columns = p.columns > 1 ? p.columns < 64 ? p.columns : 64 : 1;
    VividNode n = {.id = key, .role = VV_LIST, .width = VV_FILL, .label = p.label, .align = VV_STRETCH,
        .disabled = p.disabled, .fade = p.disabled ? 0.5f : 0};
    VV_PLACE(n, p);
    const bool grows = n.height != 0 || n.grow > 0, scrolls = grows || n.max_height > 0;
    Pick made = {VV_WIRE(key, p), p.selectable ? p.selected : VV_NO_OPTION, columns, scrolls};
    if (made.selected >= 0 && (uint64_t)made.selected >= p.count) made.selected = VV_NO_OPTION;
    const Pick *pick_copy = vivid_copy(ui, &made, sizeof(made));
    if (p.selectable && !p.disabled) {
        n.focusable = true;
        n.ring = t->primary;
        n.radius = vv_corner(t, VV_SCALE_AUTO);
        n.handler = keys;
        n.context = (void *)(uintptr_t)pick_copy;
    }
    const VividId id = vivid_node(ui, parent, n);
    if (id == VV_NONE || !pick_copy) return id;
    if (!k->order.count) {
        if (p.none) p.none(ui, id, p.data);
        else vv_nothing(ui, id, p.empty ? p.empty : "Nothing to show");
        return id;
    }
    Items s = {&p, t, k, pick_copy, key, columns, vv_space(t, p.gap, VV_SM)};
    const size_t rows = (k->order.count - 1) / columns + 1;
    if (scrolls) {
        VvRollState *roll = vv_roll_state(ui, key);
        if (roll && roll->goal.live && roll->goal.data) {
            const size_t shown = vv_order_find(&k->order, roll->goal.row);
            roll->goal.live = shown != SIZE_MAX;
            roll->goal.row = shown / columns;
            roll->goal.data = false;
        }
        VividNode body = {.width = VV_FILL, .grow = grows, .max_height = grows ? 0 : n.max_height};
        vv_roll(ui, id, body, (VvRoll){.wire = made.wire, .view = vivid_subkey(key, "rows"), .count = rows,
            .row = row, .data = &s, .varied = p.varied, .gap = s.gap, .role = VV_GROUP});
        return id;
    }
    const VividId body = VV_NODE(ui, id, .align = VV_STRETCH, .gap = s.gap);
    for (size_t i = 0; i < rows && body != VV_NONE && !ui->overflow; ++i) row(ui, body, i, &s);
    return id;
}
