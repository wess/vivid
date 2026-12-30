#include "../pane.h"

static unsigned deepest(const VividPanes *p) {
    unsigned most = 0;
    for (uint32_t at = vv_pane_first(p, p->root); at; at = vv_pane_next(p, at)) {
        const unsigned depth = vv_cell_depth(p, at);
        if (depth > most) most = depth;
    }
    return most;
}

static bool overlap(const VividPanes *a, const VividPanes *b) {
    for (size_t i = 0; i < b->count; ++i)
        for (size_t k = 0; k < b->cells[i].count; ++k)
            if (vv_pane_holding(a, b->cells[i].items[k])) return true;
    return false;
}

static uint32_t *reserve(VividPanes *p, const VividPanes *other, bool split) {
    uint32_t *ids = calloc(other->count + 1, sizeof(*ids));
    bool ok = ids != NULL;
    for (size_t i = 0; i < other->count + split && ok; ++i)
        if (i == other->count || other->cells[i].name) ok = (ids[i] = vv_cell_add(p)) != 0;
    if (ok) return ids;
    for (size_t i = 0; ids && i <= other->count; ++i) vv_cell_drop(p, ids[i]);
    free(ids);
    return NULL;
}

bool vivid_panes_join(VividPanes *p, VividPane pane, VividPaneSide side, VividPanes *other) {
    const uint32_t at = p && other && p != other && vv_is_edge(side) ? vv_pane_cell(p, pane) : 0;
    if (!at || !vv_cell_of(other, vv_pane_first(other, other->root))->count || overlap(p, other))
        return false;
    const bool split = vv_cell_of(p, at)->count > 0;
    if (split && vv_cell_depth(p, at) + 1 + deepest(other) > VV_SPLIT_DEPTH) return false;
    uint32_t *ids = reserve(p, other, split);
    if (!ids) return false;
    for (size_t i = 0; i < other->count; ++i) {
        VvCell *from = &other->cells[i];
        if (!ids[i]) continue;
        VvCell *to = vv_cell_of(p, ids[i]);
        const VividPane name = to->name;
        *to = *from;
        to->name = name;
        to->up = from->up ? ids[from->up - 1] : 0;
        to->first = from->split ? ids[from->first - 1] : 0;
        to->second = from->split ? ids[from->second - 1] : 0;
        if (from->name == other->focused) p->focused = name;
        *from = (VvCell){0};
    }
    const uint32_t root = ids[other->root - 1];
    if (split) vv_cell_split(p, at, root, ids[other->count], side);
    else {
        vv_cell_swap(p, at, root);
        vv_cell_drop(p, at);
    }
    free(ids);
    p->zoomed = other->zoomed = false;
    other->count = other->unused = 0; /* The array has room, so a new root can't fail. */
    other->root = vv_cell_add(other);
    other->focused = vv_cell_of(other, other->root)->name;
    return true;
}
