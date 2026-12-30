#include "../data.h"

typedef struct { bool lifted; size_t from, at, stop; } Held;
typedef struct { VvWire wire; VividKey *rows; size_t count; const char *kind; bool across; } Sort;

static Held *held(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "sortable"), sizeof(Held), NULL);
}

static void send(Vivid *ui, const Sort *s, size_t from, size_t to) {
    VvWire wire = s->wire;
    wire.index = (int64_t)from;
    if (from != to) vv_send(ui, &wire, (VividEvent){.kind = VV_DROP, .value = (float)to});
}

static void focus(Vivid *ui, const Sort *s, Held *h, size_t row) {
    h->stop = row;
    vivid_focus_key(ui, s->rows[row]);
    ui->dirty = true;
}

static bool key(Vivid *ui, const Sort *s, Held *h, size_t row, const VividEvent *e) {
    const unsigned m = e->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER);
    const VividKeyboardKey back = s->across ? VV_LEFT : VV_UP,
        on = s->across ? VV_RIGHT : VV_DOWN, k = e->keyboard;
    if (m & ~(unsigned)VV_ALT) return false;
    if (k == VV_SPACE || (k == VV_ENTER && h->lifted)) {
        h->lifted = !h->lifted;
        h->from = h->at = row;
        ui->dirty = true;
        return true;
    }
    if (k == VV_ESCAPE && h->lifted) {
        h->lifted = false;
        send(ui, s, row, h->from);
        focus(ui, s, h, h->from < s->count ? h->from : row);
        return true;
    }
    size_t to = row;
    if (k == back) to = row ? row - 1 : 0;
    else if (k == on) to = row + 1 < s->count ? row + 1 : row;
    else if (k == VV_HOME) to = 0;
    else if (k == VV_END) to = s->count - 1;
    else return false;
    if (m || h->lifted) { send(ui, s, row, to); h->at = to; }
    if (to != row) focus(ui, s, h, to);
    return true;
}

static bool row_event(Vivid *ui, const VividEvent *e, void *context) {
    const Sort *s = context;
    Held *h = held(ui, s->wire.key);
    const size_t row = (size_t)e->index;
    if (!h || row >= s->count) return false;
    if (e->kind == VV_FOCUS) {
        if (e->value > 0) h->stop = row;
        else if (h->lifted && row == h->at) h->lifted = false;
        return false;
    }
    if (e->kind == VV_PRESS) return true;
    if (e->kind != VV_KEY_DOWN || (e->target && e->target != e->key)) return false;
    return key(ui, s, h, row, e);
}

static bool list_event(Vivid *ui, const VividEvent *e, void *context) {
    const Sort *s = context;
    const size_t from = (size_t)(uintptr_t)e->data - 1;
    if (e->kind != VV_DROP || !e->data || from >= s->count) return false;
    const size_t slot = vv_drag_slot(ui, s->rows, s->count, (VividPoint){e->x, e->y}, s->across);
    const size_t to = slot > from ? slot - 1 : slot;
    send(ui, s, from, to);
    focus(ui, s, held(ui, s->wire.key), to);
    ui->focus_visible = false;
    return true;
}

VividId vivid_sortablelist(Vivid *ui, VividId parent, VividSortableList p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "sortablelist"),
        box = vivid_subkey(key, "rows");
    Held *h = held(ui, key);
    if (!p.row || p.count > VV_MAX_NODES) p.count = 0;
    Sort made = {.wire = VV_WIRE(key, p), .count = p.count, .across = p.horizontal,
        .kind = vivid_format(ui, "vvrow%016llx", (unsigned long long)key)};
    made.rows = p.count ? vv_alloc(&ui->arena, p.count * sizeof(*made.rows)) : NULL;
    if (!h || !made.kind || (p.count && !made.rows)) return VV_NONE;
    for (size_t i = 0; i < p.count; ++i) made.rows[i] = vivid_indexkey(box, i);
    Sort *s = vivid_copy(ui, &made, sizeof(made));
    if (h->stop >= p.count) h->stop = 0;
    if (h->lifted && h->at >= p.count) h->lifted = false;

    const float gap = p.gap < 0 ? 0 : p.gap > 0 ? p.gap : 4;
    VividNode n = {.id = key, .role = VV_LIST, .width = VV_FILL, .label = p.label,
        .accept = p.disabled ? NULL : made.kind, .handler = list_event, .context = s, .align = VV_STRETCH};
    VV_PLACE(n, p);
    if (n.height != 0 || n.max_height > 0 || p.horizontal) {
        n.role = VV_SCROLL;
        n.keep_scroll = true;
        n.scroll_across = p.horizontal;
    }
    const VividId id = vivid_node(ui, parent, n);
    if (id == VV_NONE || !s) return id;
    VividKey source = 0;
    void *data = NULL;
    VividPoint at;
    const char *kind = vivid_dragging(ui, &source, &data, &at);
    const bool dragging = kind && !strcmp(kind, made.kind);
    const size_t from = dragging ? (size_t)(uintptr_t)data - 1 : SIZE_MAX;
    const VividId rows = VV_NODE(ui, id, .id = box, .flow = p.horizontal ? VV_ROW : VV_COLUMN,
        .align = VV_STRETCH, .gap = gap, .rigid = p.horizontal);
    for (size_t i = 0; i < p.count && rows != VV_NONE; ++i) {
        const bool lifted = h->lifted && h->at == i;
        const char *name = p.name ? p.name(i, p.data) : NULL;
        VividNode r = {.id = made.rows[i], .role = VV_LIST_ITEM, .flow = VV_ROW, .align = VV_CENTER,
            .index = (int64_t)i, .handler = row_event, .label = name ? name : vivid_format(ui, "Item %zu",
            i + 1), .context = s, .focusable = !p.disabled, .rigid = true, .tab_index = i == h->stop ? 0 : -1,
            .ring = t->primary, .radius = vv_corner(t, VV_SCALE_AUTO), .disabled = p.disabled,
            .fade = p.disabled || i == from ? 0.5f : 0};
        if (lifted) { r.shadow = 12; r.shadow_y = 3; r.shade = VV_RGBA(0x000000, t->dark ? 0.5f : 0.18f); }
        VividNode g = {.width = 22, .align = VV_CENTER, .justify = VV_CENTER, .self = VV_SELF_STRETCH,
            .rigid = true, .cursor = VV_CURSOR_GRAB};
        VividNode *grip = p.grip ? &g : &r;
        if (!p.disabled) {
            grip->drag = made.kind;
            grip->drag_data = (void *)(uintptr_t)(i + 1);
            grip->cursor = VV_CURSOR_GRAB;
        }
        if (p.grip) g.id = vivid_subkey(made.rows[i], "grip");
        const VividId line = vivid_node(ui, rows, r);
        if (line == VV_NONE) break;
        if (p.grip)
            vv_icon(ui, vivid_node(ui, line, g), p.horizontal ? "grip-horizontal" : "grip-vertical", 16,
                t->dimmed);
        const VividId body = VV_NODE(ui, line, .grow = p.horizontal ? 0 : 1, .align = VV_STRETCH);
        if (body != VV_NONE) p.row(ui, body, i, p.data);
    }
    if (from < p.count) {
        const size_t slot = vv_drag_slot(ui, made.rows, p.count, at, p.horizontal);
        const bool still = slot == from || slot == from + 1;
        if (!still && ui->drag.over == key)
            vv_drag_mark(ui, rows, box, made.rows, p.count, slot, p.horizontal, gap);
        const char *name = p.name ? p.name(from, p.data) : NULL;
        vv_drag_chip(ui, id, name ? name : vivid_format(ui, "Item %zu", from + 1));
        vv_drag_scroll(ui, id, p.horizontal);
    }
    return id;
}
