#include "pane.h"

typedef struct { const VividPaneGroup *p; const VvGroup *g; } View;
typedef struct { const VvGroup *group; VividPane name; bool vertical; float size, ratio; } Divider;
typedef struct { float grab; bool held, moved; } Hold;

static Hold *hold(Vivid *ui, const VvGroup *g) {
    return vivid_state(ui, vivid_subkey(g->wire.key, "hold"), sizeof(Hold), NULL);
}

static VividKey split_key(const VvGroup *g, VividPane name) {
    return vivid_indexkey(vivid_subkey(g->wire.key, "split"), name);
}

static bool divide(Vivid *ui, const Divider *d, float ratio) {
    const uint32_t id = vv_cell_named(d->group->panes, d->name);
    if (!id || !vv_cell_of(d->group->panes, id)->split) return false;
    float *now = &vv_cell_of(d->group->panes, id)->ratio;
    ratio = vv_split_clamp(ratio);
    if (*now == ratio) return false;
    *now = ratio;
    ui->dirty = true;
    return true;
}

static void divided(Vivid *ui, const Divider *d) {
    vv_group_send(ui, d->group, VV_DRAG, 0, (VividEvent){.value = 1});
}

static bool divider_event(Vivid *ui, const VividEvent *e, void *context) {
    const Divider *d = context;
    Hold *h = hold(ui, d->group);
    VividRect r;
    if (!h || !vivid_rect(ui, split_key(d->group, d->name), &r)) return false;
    const float extent = fmaxf((d->vertical ? r.h : r.w) - d->size, 1),
        at = (d->vertical ? e->y - r.y : e->x - r.x) - d->size / 2;
    if (e->kind == VV_POINTER_DOWN && e->button == VV_PRIMARY) {
        *h = (Hold){.grab = at - d->ratio * extent, .held = e->clicks != 2};
        if (!h->held && divide(ui, d, 0.5f)) divided(ui, d);
        return true;
    }
    if (e->kind == VV_DRAG) {
        if (h->held && divide(ui, d, (at - h->grab) / extent)) h->moved = true;
        return true;
    }
    if (e->kind == VV_POINTER_UP && h->moved) {
        h->moved = false;
        divided(ui, d);
        return true;
    }
    if (e->kind == VV_PRESS) return true;
    if (e->kind != VV_KEY_DOWN || e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER)) return false;
    const VividKeyboardKey k = e->keyboard, back = d->vertical ? VV_UP : VV_LEFT,
        on = d->vertical ? VV_DOWN : VV_RIGHT;
    const float step = (e->modifiers & VV_SHIFT ? 64 : 16) / extent;
    float to = d->ratio;
    if (k == back) to -= step;
    else if (k == on) to += step;
    else if (k == VV_HOME) to = 0;
    else if (k == VV_END) to = 1;
    else if (k == VV_ENTER) to = 0.5f;
    else return false;
    if (divide(ui, d, to)) divided(ui, d);
    return true;
}

/* Callbacks and handlers can change the layout, so this works on a copy. */
static VvPane *copy(Vivid *ui, const View *v, const VvCell *c, VividTab **tabs) {
    VvPane *p = vv_alloc(&ui->arena, sizeof(*p));
    if (!p) return NULL;
    *p = (VvPane){.group = v->g, .name = c->name};
    p->strip = (VvTabs){.wire = {.key = vivid_indexkey(vivid_subkey(v->g->wire.key, "pane"), c->name),
        .on = vv_pane_strip_event, .context = p}, .count = c->count, .active = c->count ? (int64_t)c->active :
        VV_NO_OPTION, .kind = v->g->kind, .closes = !v->p->no_close && !v->g->wire.disabled};
    if (!c->count) return p;
    p->items = vivid_copy(ui, c->items, c->count * sizeof(*c->items));
    p->strip.tabs = vv_alloc(&ui->arena, c->count * sizeof(*p->strip.tabs));
    p->strip.items = vv_alloc(&ui->arena, c->count * sizeof(*p->strip.items));
    *tabs = vv_alloc(&ui->arena, c->count * sizeof(**tabs));
    if (!p->items || !p->strip.tabs || !p->strip.items || !*tabs) return NULL;
    for (size_t i = 0; i < p->strip.count; ++i) {
        VividTab *tab = &(*tabs)[i];
        *tab = (VividTab){0};
        if (v->p->tab) v->p->tab(ui, p->items[i], tab, v->p->data);
        if (!tab->label) tab->label = "Untitled";
        p->strip.tabs[i] = vivid_indexkey(v->g->tabs, p->items[i]);
        p->strip.items[i] = *tab;
        p->strip.items[i].label = vivid_copy(ui, tab->label, strlen(tab->label) + 1);
        p->strip.items[i].icon = NULL;
    }
    return p;
}

static void pane(Vivid *ui, VividId parent, const View *v, const VvCell *c, VividNode n, VvEdges edges) {
    VividTab *tabs = NULL;
    const VvPane *p = copy(ui, v, c, &tabs);
    if (!p) return;
    const VvTabs *s = &p->strip;
    n.id = s->wire.key;
    n.align = VV_STRETCH;
    n.clip = true;
    n.handler = vv_pane_event;
    n.context = (void *)(uintptr_t)p;
    const VividId id = vivid_node(ui, parent, n);
    if (id == VV_NONE) return;
    vv_pane_bar(ui, id, v->p, p, tabs, edges);
    const VividKey key = vivid_subkey(s->wire.key, "body");
    const VividId body = VV_NODE(ui, id, .id = key, .width = VV_FILL, .height = VV_FLEX(1),
        .align = VV_STRETCH, .clip = true, .fill = vivid_theme(ui)->surface, .accept = v->g->kind,
        .handler = vv_pane_body_event, .context = (void *)(uintptr_t)p);
    if (body == VV_NONE) return;
    if (s->count) {
        const uint64_t item = p->items[s->active];
        const VividId inside = VV_NODE(ui, body, .id = vivid_indexkey(vivid_subkey(v->g->wire.key, "item"),
            item), .role = VV_GROUP, .width = VV_FILL, .height = VV_FILL, .align = VV_STRETCH,
            .label = s->items[s->active].label);
        if (v->p->content && inside != VV_NONE) v->p->content(ui, inside, item, v->p->data);
    } else if (v->p->empty) v->p->empty(ui, body, v->p->data);
    else vv_nothing(ui, body, "No open tabs");
    VividKey source;
    VividRect r;
    uint64_t item;
    if (ui->drag.over != key || !vivid_dragging(ui, &source, NULL, NULL) ||
            !vv_group_dragged(v->g, source, &item) || !vivid_rect(ui, key, &r)) return;
    const VividPaneSide side = vv_drop_side(r, ui->pointer);
    bool own = false;
    for (size_t i = 0; i < s->count; ++i) own |= p->items[i] == item;
    if (!own || (side != VV_PANE_CENTER && s->count > 1)) vv_drop_overlay(ui, body, side);
}

static void cell(Vivid *ui, VividId parent, const View *v, uint32_t id, VividNode n,
                 VvEdges edges, unsigned depth) {
    if (parent == VV_NONE || !id || id > v->g->panes->count || depth > VV_SPLIT_DEPTH) return;
    const VvCell c = *vv_cell_of(v->g->panes, id);
    if (!c.name) return;
    if (!c.split) { pane(ui, parent, v, &c, n, edges); return; }
    n.id = split_key(v->g, c.name);
    n.flow = c.vertical ? VV_COLUMN : VV_ROW;
    n.align = VV_STRETCH;
    n.clip = true;
    const VividId box = vivid_node(ui, parent, n);
    if (box == VV_NONE) return;
    const VividNode first = {.width = c.vertical ? VV_FILL : VV_FLEX(c.ratio),
        .height = c.vertical ? VV_FLEX(c.ratio) : VV_FILL};
    const VividNode second = {.width = c.vertical ? VV_FILL : VV_FLEX(1 - c.ratio),
        .height = c.vertical ? VV_FLEX(1 - c.ratio) : VV_FILL};
    cell(ui, box, v, c.first, first, (VvEdges){edges.top, edges.left, edges.right && c.vertical}, depth + 1);
    const Divider made = {.group = v->g, .name = c.name, .vertical = c.vertical, .size = 6, .ratio = c.ratio};
    vv_divider(ui, box, (VvDivider){.key = vivid_indexkey(vivid_subkey(v->g->wire.key, "divider"), c.name),
        .label = "Resize panes", .vertical = c.vertical, .disabled = v->g->wire.disabled, .size = made.size,
        .at = c.ratio, .handler = divider_event, .context = vivid_copy(ui, &made, sizeof(made))});
    cell(ui, box, v, c.second, second, (VvEdges){edges.top && !c.vertical, edges.left && c.vertical,
        edges.right}, depth + 1);
}

VividId vivid_panegroup(Vivid *ui, VividId parent, VividPaneGroup p) {
    if (!p.panes) return VV_NONE;
    const VividKey key = VV_KEYED(ui, parent, p, "panegroup");
    const VvGroup made = {.wire = VV_WIRE(key, p), .panes = p.panes, .tabs = vivid_subkey(key, "tab"),
        .tears = p.tear_off, .kind = p.no_move || p.disabled ? NULL : vivid_format(ui, "vvpane%016llx",
        (unsigned long long)key)};
    const VvGroup *g = vivid_copy(ui, &made, sizeof(made));
    if (!g || !hold(ui, g)) return VV_NONE;
    VividNode n = {.id = key, .width = VV_FILL, .height = VV_FILL, .align = VV_STRETCH, .clip = true};
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    if (id == VV_NONE) return id;
    const View v = {&p, g};
    const uint32_t zoomed = p.panes->zoomed ? vv_pane_cell(p.panes, 0) : 0;
    cell(ui, id, &v, zoomed ? zoomed : p.panes->root, (VividNode){.width = VV_FILL, .height = VV_FLEX(1)},
        (VvEdges){true, true, true}, 0);
    VividKey source;
    uint64_t item;
    if (!g->kind || !vivid_dragging(ui, &source, NULL, NULL) || strcmp(ui->drag.name, g->kind) ||
            !vv_group_dragged(g, source, &item)) return id;
    VividTab tab = {0};
    if (p.tab) p.tab(ui, item, &tab, p.data);
    vv_drag_chip(ui, id, tab.label ? tab.label : "Untitled");
    return id;
}
