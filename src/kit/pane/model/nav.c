#include "../pane.h"

static VividRect area(const VividPanes *p, uint32_t id) {
    return vv_cell_area(p, id, (VividRect){0, 0, 1000, 1000}, 0);
}

uint32_t vv_pane_beside(const VividPanes *p, uint32_t id, VividPaneSide side) {
    static const float slack = 0.01f;
    if (side < VV_PANE_LEFT || side > VV_PANE_DOWN) return 0;
    const VividRect from = area(p, id);
    const bool across = side == VV_PANE_LEFT || side == VV_PANE_RIGHT,
        back = side == VV_PANE_LEFT || side == VV_PANE_UP;
    const float start = across ? from.x : from.y, end = start + (across ? from.w : from.h);
    const float middle = across ? from.y + from.h / 2 : from.x + from.w / 2;
    uint32_t best = 0;
    float best_gap = 0, best_miss = 0, best_far = 0;
    for (uint32_t at = vv_pane_first(p, p->root); at; at = vv_pane_next(p, at)) {
        const VividRect r = area(p, at);
        const float low = across ? r.x : r.y, high = low + (across ? r.w : r.h);
        const float gap = back ? start - high : low - end;
        if (at == id || gap < -slack) continue;
        const float side_low = across ? r.y : r.x, side_high = side_low + (across ? r.h : r.w);
        const float miss = fmaxf(0, fmaxf(side_low - middle, middle - side_high)),
            far = fabsf((side_low + side_high) / 2 - middle);
        const bool same = best && fabsf(gap - best_gap) <= slack, level = same &&
            fabsf(miss - best_miss) <= slack;
        if (best && !(same ? level ? far < best_far - slack : miss < best_miss : gap < best_gap)) continue;
        best = at;
        best_gap = gap;
        best_miss = miss;
        best_far = far;
    }
    return best;
}

static bool focus(VividPanes *p, uint32_t id) {
    if (!id || vv_cell_of(p, id)->name == p->focused) return false;
    p->focused = vv_cell_of(p, id)->name;
    return true;
}

bool vivid_panes_focus(VividPanes *p, VividPane pane) { return p && focus(p, vv_pane_cell(p, pane)); }

bool vivid_panes_focus_side(VividPanes *p, VividPaneSide side) {
    const uint32_t at = p ? vv_pane_cell(p, 0) : 0;
    return at && focus(p, vv_pane_beside(p, at, side));
}

static size_t around(size_t at, int by, size_t count) {
    const int64_t n = (int64_t)count, to = ((int64_t)at + by % n) % n;
    return (size_t)(to < 0 ? to + n : to);
}

bool vivid_panes_focus_next(VividPanes *p, int by) {
    const size_t count = vivid_panes_count(p);
    if (!count) return false;
    size_t at = 0;
    while (at + 1 < count && vivid_panes_at(p, at) != p->focused) at++;
    return vivid_panes_focus(p, vivid_panes_at(p, around(at, by, count)));
}

bool vivid_panes_tab_next(VividPanes *p, int by) {
    const uint32_t id = p ? vv_pane_cell(p, 0) : 0;
    VvCell *c = id ? vv_cell_of(p, id) : NULL;
    if (!c || !c->count) return false;
    const size_t to = around(c->active, by, c->count);
    if (to == c->active) return false;
    c->active = to;
    return true;
}

bool vivid_panes_resize(VividPanes *p, VividPaneSide side, float by) {
    const uint32_t split = vivid_panes_divider(p, 0, side);
    if (side == VV_PANE_LEFT || side == VV_PANE_UP) by = -by;
    return split && vivid_panes_ratio_set(p, split, vivid_panes_ratio(p, split) + by);
}

void vivid_panes_equalize(VividPanes *p) {
    for (size_t i = 0; p && i < p->count; ++i) p->cells[i].ratio = 0.5f;
}

void vivid_panes_zoom(VividPanes *p, bool on) { if (p) p->zoomed = on; }
bool vivid_panes_zoomed(const VividPanes *p) { return p && p->zoomed; }
