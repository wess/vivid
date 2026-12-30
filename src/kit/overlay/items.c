#include "items.h"

typedef struct { const VividMenuItem *items; size_t count; } Level;
typedef struct { VvMenuPanel panel; Level levels[VV_MENU_DEPTH]; unsigned depth, turn; } Menu;

VvMenuState *vv_menu_state(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "menu"), sizeof(VvMenuState), NULL);
}

void vv_menu_open(VvMenuState *s) {
    s->open = true;
    s->turn++;
    s->depth = 0;
    s->at[0] = -1;
    s->typing = (VvList){.at = -1};
}

static bool inert(const VividMenuItem *i) { return i->disabled || !vv_menu_label(i) || vv_menu_heading(i); }

static int64_t first_of(const VividMenuItem *items, size_t count) {
    for (size_t i = 0; i < count; ++i) if (!inert(&items[i])) return (int64_t)i;
    return -1;
}

void vv_menu_first(VvMenuState *s, const VividMenuItem *items, size_t count) {
    s->at[0] = first_of(items, count);
}

static bool row(const void *rows, size_t i, const char **label) {
    const VividMenuItem *item = (const VividMenuItem *)rows + i;
    *label = vv_menu_label(item);
    return !inert(item);
}

static void descend(Menu *m, VvMenuState *s, unsigned level, bool first, const VividMenuItem *item) {
    if (level + 1 >= VV_MENU_DEPTH) return;
    m->levels[level + 1] = (Level){item->items, item->count};
    m->depth = level + 2;
    s->depth = level + 1;
    s->at[level + 1] = first ? first_of(item->items, item->count) : -1;
}

void vv_menu_run(Vivid *ui, const VvWire *w, const VividMenuItem *item) {
    if (item->system != VV_MENU_NONE) { vv_menu_system(ui, item->system); return; }
    VividEvent e = {.kind = VV_INVOKE, .ui = ui, .key = w->key, .action = item->action,
                          .text = item->label, .index = w->index, .value = item->checked ? 0 : 1};
    vv_cause(ui, &e);
    if (!w->on || !w->on(ui, &e, w->context)) vivid_invoke(ui, item->action);
}

static bool choose(Vivid *ui, Menu *m, VvMenuState *s, unsigned level, bool keyboard) {
    const Level *l = &m->levels[level];
    const int64_t at = s->at[level];
    if (at < 0 || (size_t)at >= l->count || inert(&l->items[at])) return true;
    const VividMenuItem item = l->items[at];
    if (item.count) { descend(m, s, level, keyboard, &item); return true; }
    s->open = false;
    ui->dirty = true;
    vv_focus(ui, vv_lookup(ui, ui->trap_return), ui->focus_visible);
    vv_menu_run(ui, &m->panel.wire, &item);
    return true;
}

static bool keys(Vivid *ui, Menu *m, VvMenuState *s, const VividEvent *e) {
    const unsigned level = s->depth;
    const Level *l = &m->levels[level < m->depth ? level : m->depth - 1];
    s->typing.at = s->at[level];
    if (vv_list_key(ui, &s->typing, e, l->items, l->count, row)) { s->at[level] = s->typing.at; return true; }
    if (e->kind != VV_KEY_DOWN) return false;
    const int64_t at = s->at[level];
    const bool sub = at >= 0 && (size_t)at < l->count && l->items[at].count && !l->items[at].disabled;
    switch (e->keyboard) {
        case VV_ENTER: case VV_SPACE: return choose(ui, m, s, level, true);
        case VV_RIGHT: if (sub) { descend(m, s, level, true, &l->items[at]); return true; } break;
        case VV_LEFT: if (level) { s->depth--; return true; } break;
        case VV_TAB: s->open = false; return true;
        default: break;
    }
    s->next = NULL;
    const bool used = m->panel.keys && m->panel.keys(ui, e, m->panel.context);
    if (s->next) { m->levels[0] = (Level){s->next->items, s->next->count}; m->depth = 1; m->turn = s->turn; }
    s->next = NULL;
    return used;
}

static bool panel(Vivid *ui, const VividEvent *e, void *context) {
    Menu *m = context;
    VvMenuState *s = vv_menu_state(ui, m->panel.wire.key);
    if (!s || !s->open) return false;
    if (e->kind == VV_OUTSIDE && vivid_key_hovered(ui, m->panel.anchor_to)) return false;
    if (e->kind == VV_OUTSIDE) { s->open = false; return true; }
    if (e->kind == VV_DISMISS) { if (s->depth) s->depth--; else s->open = false; return true; }
    if (m->turn != s->turn && (e->kind == VV_KEY_DOWN || e->kind == VV_TEXT_INPUT)) return true;
    if (keys(ui, m, s, e)) return true;
    return e->kind == VV_PRESS || e->kind == VV_MENU;
}

typedef struct { Menu *menu; Level rows; unsigned level; } Row;

static bool item(Vivid *ui, const VividEvent *e, void *context) {
    const Row *r = context;
    Menu *m = r->menu;
    VvMenuState *s = vv_menu_state(ui, m->panel.wire.key);
    if (!s || !s->open || (e->kind != VV_PRESS && (e->kind != VV_HOVER || e->value <= 0))) return false;
    m->levels[r->level] = r->rows;
    m->depth = r->level + 1;
    s->depth = r->level;
    s->at[r->level] = e->index;
    if (e->kind == VV_PRESS) return choose(ui, m, s, r->level, false);
    const VividMenuItem *over = &r->rows.items[e->index];
    if (over->count) descend(m, s, r->level, false, over);
    return true;
}

static VividKey row_key(VividKey key, unsigned level, size_t i) {
    return vivid_indexkey(vivid_indexkey(vivid_subkey(key, "item"), level), i);
}

static void show(Vivid *ui, VividId parent, Menu *m, VvMenuState *s, unsigned level) {
    const VvMenuPanel *p = &m->panel;
    const Level *l = &m->levels[level];
    VividNode n = vv_panel(ui, parent, vivid_indexkey(vivid_subkey(p->wire.key, "panel"), level));
    n.role = VV_MENU_LIST;
    n.padding = 4;
    n.min_width = 160;
    n.max_width = 360;
    n.context = m;
    if (!level) {
        n.anchor_to = p->anchor_to;
        n.anchor = p->anchor;
        n.anchor_gap = p->gap;
        n.match_width = p->match_width;
        n.trap = true;
        n.tab_index = 0;
        n.handler = panel;
        if (p->width > 0) { n.width = p->width; n.min_width = n.max_width = 0; }
        if (p->anchor == VV_AT_POINT) { n.x = s->point.x; n.y = s->point.y; }
    } else {
        n.anchor_to = row_key(p->wire.key, level - 1, (size_t)s->at[level - 1]);
        n.anchor = VV_AFTER_START;
        n.anchor_gap = 2;
        n.y = -5;
    }
    const VividId id = vivid_node(ui, parent, n);
    const VividId rows = VV_NODE(ui, id, .role = VV_SCROLL, .keep_scroll = true, .align = VV_STRETCH,
                                 .id = vivid_indexkey(vivid_subkey(p->wire.key, "rows"), level));
    const Row made = {m, *l, level};
    void *context = vivid_copy(ui, &made, sizeof(made));
    for (size_t i = 0; i < l->count; ++i) {
        const VividMenuItem *at = &l->items[i];
        if (!vv_menu_label(at)) { vv_rule(ui, rows); continue; }
        if (vv_menu_heading(at)) { vv_heading(ui, rows, at->label); continue; }
        const VividId made_row = vv_item(ui, rows, row_key(p->wire.key, level, i), (VvItem){
            .label = vv_menu_label(at), .icon = at->icon, .trailing = vv_menu_shortcut(ui, at),
                .disabled = at->disabled, .checked = at->checked, .danger = at->danger,
                .current = s->at[level] == (int64_t)i, .size = p->size}, item, context, (int64_t)i);
        if (at->count) vv_icon(ui, made_row, "chevron-right", 14, vivid_theme(ui)->dimmed);
        if (s->typing.scroll && s->at[level] == (int64_t)i) vivid_reveal(ui, row_key(p->wire.key, level, i));
    }
    if (level < s->depth) show(ui, id, m, s, level + 1);
}

void vv_menu_panels(Vivid *ui, VividId parent, VvMenuState *s, VvMenuPanel p) {
    if (!s) return;
    s->frame = ui->frame;
    if (!s->open) return;
    p.items = vv_items(ui, p.items, &p.count, VV_MENU_DEPTH);
    if (!p.count) return;
    Menu *m = vivid_copy(ui, &(Menu){.panel = p, .turn = s->turn}, sizeof(*m));
    if (!m) return;
    m->levels[0] = (Level){p.items, p.count};
    for (m->depth = 1; m->depth <= s->depth && m->depth < VV_MENU_DEPTH; ++m->depth) {
        const Level *up = &m->levels[m->depth - 1];
        const int64_t at = s->at[m->depth - 1];
        if (at < 0 || (size_t)at >= up->count || !up->items[at].count) break;
        m->levels[m->depth] = (Level){up->items[at].items, up->items[at].count};
    }
    s->depth = m->depth - 1;
    show(ui, parent, m, s, 0);
    s->typing.scroll = false;
}
