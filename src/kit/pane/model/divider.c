#include "../pane.h"

static uint32_t next(const VividPanes *p, uint32_t id) {
    uint32_t at = id ? vv_cell_of(p, id)->first : p->root;
    while (at && !vv_cell_of(p, at)->split) {
        uint32_t up = vv_cell_of(p, at)->up;
        while (up && vv_cell_of(p, up)->second == at) { at = up; up = vv_cell_of(p, at)->up; }
        at = up ? vv_cell_of(p, up)->second : 0;
    }
    return at;
}

size_t vivid_panes_dividers(const VividPanes *p, VividPaneDivider *out, size_t capacity) {
    size_t count = 0;
    for (uint32_t id = p ? next(p, 0) : 0; id; id = next(p, id), ++count) {
        const VvCell *c = vv_cell_of(p, id);
        if (out && count < capacity) out[count] = (VividPaneDivider){c->name, c->vertical, c->ratio};
    }
    return count;
}

uint32_t vivid_panes_divider(const VividPanes *p, VividPane pane, VividPaneSide side) {
    if (!p || side < VV_PANE_LEFT || side > VV_PANE_DOWN) return 0;
    const bool vertical = side == VV_PANE_UP || side == VV_PANE_DOWN;
    uint32_t id = vv_pane_cell(p, pane);
    while (id && (id = vv_cell_of(p, id)->up) && vv_cell_of(p, id)->vertical != vertical) {}
    return id ? vv_cell_of(p, id)->name : 0;
}

static VvCell *split(const VividPanes *p, uint32_t divider) {
    const uint32_t id = p && divider ? vv_cell_named(p, divider) : 0;
    return id && vv_cell_of(p, id)->split ? vv_cell_of(p, id) : NULL;
}

float vivid_panes_ratio(const VividPanes *p, uint32_t divider) {
    const VvCell *c = split(p, divider);
    return c ? c->ratio : 0;
}

bool vivid_panes_ratio_set(VividPanes *p, uint32_t divider, float ratio) {
    VvCell *c = split(p, divider);
    if (!c || !isfinite(ratio)) return false;
    const float last = c->ratio;
    c->ratio = vv_split_clamp(ratio);
    return c->ratio != last;
}
