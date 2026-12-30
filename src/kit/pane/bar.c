#include "pane.h"

static void room(Vivid *ui, VividId parent, const VividPaneGroup *g, float width, float least, bool top) {
    VV_NODE(ui, parent, .width = width, .min_width = least, .height = VV_FILL, .rigid = width > 0,
        .area = g->titlebar && top ? VV_AREA_DRAG : VV_AREA_NONE);
}

static bool create(Vivid *ui, const VividEvent *e, void *context) {
    const VvPane *p = context;
    if (e->kind == VV_PRESS) vv_group_send(ui, p->group, VV_PRESS, p->name, (VividEvent){0});
    return e->kind == VV_PRESS;
}

void vv_pane_bar(Vivid *ui, VividId parent, const VividPaneGroup *g, const VvPane *p,
                 const VividTab *tabs, VvEdges edges) {
    const VividTheme *t = vivid_theme(ui);
    const VvTabs *s = &p->strip;
    const float height = g->tab_height > 0 ? fmaxf(g->tab_height, 16) : 28, side = fminf(20, height - 4);
    const bool focused = vivid_panes_focused(p->group->panes) == p->name, disabled = p->group->wire.disabled;
    const VividKey key = vivid_subkey(s->wire.key, "bar"), list = vivid_subkey(s->wire.key, "tabs");
    const VividId id = VV_NODE(ui, parent, .id = key, .flow = VV_ROW, .align = VV_STRETCH, .width = VV_FILL,
        .height = height, .rigid = true, .fill = t->hover, .outline = t->border, .borders = {.bottom = 1},
        .clip = true, .accept = p->group->kind, .handler = vv_pane_bar_event,
        .context = (void *)(uintptr_t)p);
    if (id == VV_NONE) return;
    if (edges.top && edges.left && g->leading > 0) room(ui, id, g, g->leading, 0, true);
    VividNode view = {0};
    const VvStrip fit = vv_tabs_strip(ui, s, &view);
    const VividId scroll = vivid_node(ui, id, view);
    const VividId row = VV_NODE(ui, scroll, .id = list, .role = VV_TAB_LIST, .flow = VV_ROW,
        .align = VV_STRETCH, .rigid = true);
    VividKey source = 0;
    VividPoint at;
    const char *kind = vivid_dragging(ui, &source, NULL, &at);
    uint64_t item = 0;
    const bool dragged = kind && s->kind && !strcmp(kind, s->kind) &&
        vv_group_dragged(p->group, source, &item);
    const size_t stop = vv_tabs_stop(ui, s);
    size_t from = SIZE_MAX;
    for (size_t i = 0; i < s->count && row != VV_NONE; ++i) {
        const bool mine = dragged && p->items[i] == item;
        if (mine) from = i;
        vv_tabs_tab(ui, row, s, &tabs[i], (VvTabLook){.at = i, .size = t->text_size[0],
            .line = focused ? t->primary : t->border, .ink = focused ? t->primary : t->text,
            .handler = vv_pane_tab_event, .context = p, .stop = i == stop,
            .disabled = disabled, .dragged = mine});
    }
    if (dragged && ui->drag.over == key) {
        const size_t slot = vv_drag_slot(ui, s->tabs, s->count, at, true);
        if (from == SIZE_MAX || (slot != from && slot != from + 1))
            vv_drag_mark(ui, row, list, s->tabs, s->count, slot, true, 0);
        vv_drag_scroll(ui, scroll, true);
    }
    const VividId tools = VV_NODE(ui, id, .flow = VV_ROW, .align = VV_CENTER, .gap = 2,
        .pad = {0, 4, 0, 4}, .rigid = true);
    if (!g->no_add && !disabled)
        vv_tabs_button(ui, tools, vivid_subkey(s->wire.key, "add"), "plus", "New tab", side,
            (VividNode){.handler = create, .context = (void *)(uintptr_t)p});
    if (fit.crowded && !disabled) vv_tabs_more(ui, tools, s, tabs, VV_XS, side);
    room(ui, id, g, VV_FLEX(1), g->titlebar && edges.top ? 24 : 0, edges.top);
    if (edges.top && edges.right && g->trailing > 0) room(ui, id, g, g->trailing, 0, true);
}
