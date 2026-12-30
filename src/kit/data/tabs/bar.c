#include "tabs.h"

int64_t vivid_tab_removed(int64_t active, int64_t removed, size_t count) {
    if (!count) return 0;
    if (removed < active) active--;
    return active < 0 ? 0 : (uint64_t)active >= count ? (int64_t)count - 1 : active;
}

static bool create(Vivid *ui, const VividEvent *e, void *context) {
    const VvTabs *s = context;
    if (e->kind == VV_PRESS) vv_tabs_send(ui, s, VV_PRESS, s->count, 0);
    return e->kind == VV_PRESS;
}

static bool tab_event(Vivid *ui, const VividEvent *e, void *context) {
    const VvTabs *s = context;
    if (e->index < 0 || (size_t)e->index >= s->count) return false;
    const size_t at = (size_t)e->index;
    if (e->kind == VV_POINTER_DOWN && e->button == VV_MIDDLE) {
        if (s->closes && !s->items[at].fixed) vv_tabs_send(ui, s, VV_DISMISS, at, 0);
        return true;
    }
    if (e->kind == VV_MENU) {
        VvWire wire = s->wire;
        wire.index = e->index;
        return vv_send(ui, &wire, (VividEvent){.kind = VV_MENU, .text = s->items[at].label,
            .x = e->x, .y = e->y});
    }
    return vv_tabs_event(ui, e, context);
}

static bool strip_event(Vivid *ui, const VividEvent *e, void *context) {
    const VvTabs *s = context;
    const size_t from = (size_t)(uintptr_t)e->data - 1;
    if (e->kind != VV_DROP || !e->data || from >= s->count) return false;
    const size_t slot = vv_drag_slot(ui, s->tabs, s->count, (VividPoint){e->x, e->y}, true),
        to = slot > from ? slot - 1 : slot;
    if (to != from) vv_tabs_send(ui, s, VV_DROP, from, (float)to);
    return true;
}

VividId vivid_tabbar(Vivid *ui, VividId parent, VividTabBar p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, "tabbar"), strip = vivid_subkey(key, "strip"),
        box = vivid_subkey(key, "tabs");
    VvTabs *s = vv_tabs_copy(ui, VV_WIRE(key, p), p.tabs, p.count, p.active);
    if (!s) return VV_NONE;
    s->closes = !p.no_close;
    s->kind = p.no_reorder || p.disabled ? NULL : vivid_format(ui, "vvtab%016llx", (unsigned long long)key);
    const float side = 22, size = vv_letters(t, p.size, VV_SM);
    VividNode n = {.id = key, .width = VV_FILL, .flow = VV_ROW, .align = VV_STRETCH, .fill = t->hover,
        .outline = t->border, .borders = {.bottom = 1}, .min_height = size * 1.3f + 18};
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    if (id == VV_NONE) return id;
    VividNode view = {.accept = s->kind, .handler = strip_event, .context = s};
    const VvStrip fit = vv_tabs_strip(ui, s, &view);
    const VividId scroll = vivid_node(ui, id, view);
    const VividId tabs = VV_NODE(ui, scroll, .id = box, .role = VV_TAB_LIST, .flow = VV_ROW,
        .align = VV_STRETCH, .rigid = true);
    VividKey source = 0;
    void *data = NULL;
    VividPoint at;
    const char *kind = vivid_dragging(ui, &source, &data, &at);
    const size_t from = kind && s->kind && !strcmp(kind, s->kind) ? (size_t)(uintptr_t)data - 1 : SIZE_MAX,
        stop = vv_tabs_stop(ui, s);
    for (size_t i = 0; i < s->count && tabs != VV_NONE; ++i)
        vv_tabs_tab(ui, tabs, s, &p.tabs[i], (VvTabLook){.at = i, .size = size, .line = t->primary,
            .ink = t->primary, .handler = tab_event, .context = s, .drag_data = (void *)(uintptr_t)(i + 1),
            .stop = i == stop, .disabled = p.disabled, .dragged = i == from});
    if (from < s->count) {
        const size_t slot = vv_drag_slot(ui, s->tabs, s->count, at, true);
        if (slot != from && slot != from + 1 && ui->drag.over == strip)
            vv_drag_mark(ui, tabs, box, s->tabs, s->count, slot, true, 0);
        vv_drag_chip(ui, id, s->items[from].label);
        vv_drag_scroll(ui, scroll, true);
    }
    const VividId tools = VV_NODE(ui, id, .flow = VV_ROW, .align = VV_CENTER, .gap = 2,
        .pad = {0, 6, 0, 6}, .rigid = true);
    if (!p.no_add && !p.disabled)
        vv_tabs_button(ui, tools, vivid_subkey(key, "add"), "plus", "New tab", side,
            (VividNode){.handler = create, .context = s});
    if (fit.crowded && !p.disabled) vv_tabs_more(ui, tools, s, p.tabs, p.size, side);
    return id;
}
