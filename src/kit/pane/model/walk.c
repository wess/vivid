#include "../pane.h"

uint32_t vv_pane_cell(const VividPanes *p, VividPane pane) {
    const uint32_t id = vv_cell_named(p, pane ? pane : p->focused);
    return id && !vv_cell_of(p, id)->split ? id : 0;
}

uint32_t vv_pane_first(const VividPanes *p, uint32_t id) {
    while (id && vv_cell_of(p, id)->split) id = vv_cell_of(p, id)->first;
    return id;
}

uint32_t vv_pane_next(const VividPanes *p, uint32_t id) {
    for (uint32_t up; (up = vv_cell_of(p, id)->up); id = up)
        if (vv_cell_of(p, up)->first == id) return vv_pane_first(p, vv_cell_of(p, up)->second);
    return 0;
}

size_t vivid_panes_count(const VividPanes *p) {
    size_t count = 0;
    for (uint32_t at = p ? vv_pane_first(p, p->root) : 0; at; at = vv_pane_next(p, at)) count++;
    return count;
}

VividPane vivid_panes_at(const VividPanes *p, size_t index) {
    uint32_t at = p ? vv_pane_first(p, p->root) : 0;
    while (at && index--) at = vv_pane_next(p, at);
    return at ? vv_cell_of(p, at)->name : 0;
}

VividPane vivid_panes_focused(const VividPanes *p) { return p ? p->focused : 0; }

VividPane vivid_panes_find(const VividPanes *p, uint64_t item) {
    const uint32_t at = p ? vv_pane_holding(p, item) : 0;
    return at ? vv_cell_of(p, at)->name : 0;
}

size_t vivid_panes_items(const VividPanes *p, VividPane pane, const uint64_t **items) {
    const uint32_t at = p ? vv_pane_cell(p, pane) : 0;
    if (items) *items = at ? vv_cell_of(p, at)->items : NULL;
    return at ? vv_cell_of(p, at)->count : 0;
}

bool vivid_panes_active(const VividPanes *p, VividPane pane, uint64_t *item) {
    const uint32_t at = p ? vv_pane_cell(p, pane) : 0;
    if (!at || !vv_cell_of(p, at)->count) return false;
    if (item) *item = vv_cell_of(p, at)->items[vv_cell_of(p, at)->active];
    return true;
}
