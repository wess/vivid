#include "../pane.h"

VividPanes *vivid_panes(const uint64_t *items, size_t count) {
    VividPanes *p = calloc(1, sizeof(*p));
    if (!p) return NULL;
    p->root = vv_cell_add(p);
    bool done = p->root;
    for (size_t i = 0; items && i < count && done; ++i)
        done = vv_pane_insert(vv_cell_of(p, p->root), items[i], i);
    if (!done || vv_items_repeat(p)) { vivid_panes_free(p); return NULL; }
    vv_cell_of(p, p->root)->active = 0;
    p->focused = vv_cell_of(p, p->root)->name;
    return p;
}

void vivid_panes_free(VividPanes *p) {
    if (p) vv_cells_free(p);
    free(p);
}

bool vivid_panes_activate(VividPanes *p, uint64_t item) {
    const uint32_t at = p ? vv_pane_holding(p, item) : 0;
    if (!at) return false;
    VvCell *c = vv_cell_of(p, at);
    const size_t index = vv_pane_index(c, item);
    if (c->active == index && p->focused == c->name) return false;
    c->active = index;
    p->focused = c->name;
    return true;
}

bool vivid_panes_open(VividPanes *p, uint64_t item, VividPane pane) {
    if (!p) return false;
    if (vv_pane_holding(p, item)) return vivid_panes_activate(p, item);
    const uint32_t at = vv_pane_cell(p, pane);
    if (!at || !vv_pane_insert(vv_cell_of(p, at), item, SIZE_MAX)) return false;
    p->focused = vv_cell_of(p, at)->name;
    return true;
}

VividPane vivid_panes_split(VividPanes *p, VividPane pane, VividPaneSide side, uint64_t item) {
    const uint32_t at = p ? vv_pane_cell(p, pane) : 0;
    if (!at || !vv_is_edge(side)) return 0;
    const uint32_t from = vv_pane_holding(p, item);
    const size_t count = vv_cell_of(p, at)->count;
    if (from == at && count == 1) return 0;
    if (!count) return vivid_panes_open(p, item, vv_cell_of(p, at)->name) ? p->focused : 0;
    if (vv_cell_depth(p, at) >= VV_SPLIT_DEPTH) return 0;
    const uint32_t made = vv_cell_add(p), split = made ? vv_cell_add(p) : 0;
    if (!split || !vv_pane_insert(vv_cell_of(p, made), item, 0)) {
        vv_cell_drop(p, made);
        vv_cell_drop(p, split);
        return 0;
    }
    vv_cell_split(p, at, made, split, side);
    if (from) vv_pane_take(p, from, item);
    p->zoomed = false;
    return p->focused = vv_cell_of(p, made)->name;
}

bool vivid_panes_move(VividPanes *p, uint64_t item, VividPane pane, VividPaneSide side, size_t index) {
    const uint32_t from = p ? vv_pane_holding(p, item) : 0, at = from ? vv_pane_cell(p, pane) : 0;
    if (!at) return false;
    if (side != VV_PANE_CENTER) return vivid_panes_split(p, vv_cell_of(p, at)->name, side, item);
    VvCell *to = vv_cell_of(p, at);
    if (from != at) {
        if (!vv_pane_insert(to, item, index)) return false;
        vv_pane_take(p, from, item);
        p->focused = to->name;
        return true;
    }
    const size_t old = vv_pane_index(to, item);
    if (index >= to->count) index = to->count - 1;
    if (old == index) return false;
    const uint64_t shown = to->items[to->active];
    if (old < index) memmove(to->items + old, to->items + old + 1, (index - old) * sizeof(*to->items));
    else memmove(to->items + index + 1, to->items + index, (old - index) * sizeof(*to->items));
    to->items[index] = item;
    to->active = vv_pane_index(to, shown);
    return true;
}

bool vivid_panes_close(VividPanes *p, uint64_t item) {
    const uint32_t at = p ? vv_pane_holding(p, item) : 0;
    if (at) vv_pane_take(p, at, item);
    return at;
}
