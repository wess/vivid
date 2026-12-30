#include "dialog.h"
#include "items.h"
#include "match.h"

enum { ROWS = 100, PAGE = 8 };
typedef struct { size_t at; bool scroll; } State;
typedef struct { VvWire wire; VividSpotlightItem *rows; size_t count; } Spot;

static State *state(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "spotlight"), sizeof(State), NULL);
}

static bool choose(Vivid *ui, const Spot *s, size_t at) {
    if (at >= s->count || s->rows[at].disabled) return true;
    const VividSpotlightItem *item = &s->rows[at];
    const VvWire w = s->wire;
    const VividKey back = ui->trap_return;
    vv_send(ui, &w, (VividEvent){.kind = VV_DISMISS});
    vv_focus(ui, vv_lookup(ui, back), ui->focus_visible);
    VividEvent e = {.kind = VV_INVOKE, .ui = ui, .key = w.key, .action = item->action,
        .text = item->label, .index = item->index};
    vv_cause(ui, &e);
    if ((w.on && w.on(ui, &e, w.context)) || !item->action) return true;
    if (!vv_dispatch(ui, vv_lookup(ui, ui->focus), e)) vv_app_event(ui, e);
    return true;
}

static size_t move(const Spot *s, size_t at, int64_t by) {
    const int64_t n = (int64_t)s->count, step = by < 0 ? -1 : 1;
    int64_t to = (int64_t)at + by;
    if (by == 1 || by == -1) to = to < 0 ? n - 1 : to >= n ? 0 : to;
    else to = to < 0 ? 0 : to >= n ? n - 1 : to;
    for (int64_t tries = 0; tries < n; ++tries, to = (to + step + n) % n)
        if (!s->rows[to].disabled) return (size_t)to;
    return at;
}

static bool search(Vivid *ui, const VividEvent *e, void *context) {
    const Spot *s = context;
    State *now = state(ui, s->wire.key);
    if (!now) return false;
    if (e->kind == VV_CHANGE) { *now = (State){.scroll = true}; ui->dirty = true; return true; }
    if (e->kind == VV_SUBMIT) return choose(ui, s, now->at);
    if (e->kind != VV_KEY_DOWN || (e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER | VV_SHIFT))) return false;
    const int64_t by = e->keyboard == VV_DOWN ? 1 : e->keyboard == VV_UP ? -1 :
        e->keyboard == VV_PAGE_DOWN ? PAGE : e->keyboard == VV_PAGE_UP ? -PAGE : 0;
    if (!by) return false;
    if (s->count) *now = (State){move(s, now->at, by), true};
    return true;
}

static bool pick(Vivid *ui, const VividEvent *e, void *context) {
    const Spot *s = context;
    State *now = state(ui, s->wire.key);
    if (e->kind == VV_PRESS) return choose(ui, s, (size_t)e->index);
    if (!now || e->kind != VV_POINTER_MOVE || now->at == (size_t)e->index) return false;
    *now = (State){.at = (size_t)e->index};
    return true;
}

static size_t filter(Vivid *ui, const VividSpotlight *p, const char *query, Spot *s) {
    const size_t limit = p->limit ? p->limit : ROWS, room = p->count < limit ? p->count : limit;
    size_t total = 0;
    if (!room || room > SIZE_MAX / sizeof(*s->rows)) return 0;
    s->rows = vv_alloc(&ui->arena, room * sizeof(*s->rows));
    if (!s->rows) { ui->overflow = true; return 0; }
    for (size_t i = 0; i < p->count; ++i) {
        const VividSpotlightItem *item = &p->items[i];
        if (!vv_matches(query, (const char *[]){item->label, item->detail, item->group, item->keywords}, 4))
            continue;
        if (total++ >= room) continue;
        VividSpotlightItem *row = &s->rows[s->count++];
        *row = *item;
        row->label = vivid_format(ui, "%s", item->label ? item->label : "");
    }
    return total;
}

static void row(Vivid *ui, VividId list, Spot *s, size_t i, bool current) {
    const VividTheme *t = vivid_theme(ui);
    const VividSpotlightItem *item = &s->rows[i];
    const char *keys = item->shortcut ? vv_strokes(ui, item->shortcut) : vivid_shortcut(ui, item->action);
    const VividId id = VV_NODE(ui, list, .role = VV_MENU_ITEM, .label = item->label,
        .id = vivid_indexkey(vivid_subkey(s->wire.key, "row"), i), .flow = VV_ROW, .align = VV_CENTER,
        .gap = 10, .pad = {8, 10, 8, 10}, .radius = 6, .rigid = true,
        .fill = current ? vv_soft(t, (VividColor){0}) : (VividColor){0}, .handler = pick, .context = s,
        .index = (int64_t)i, .focusable = true, .tab_index = VV_KEEP_FOCUS, .no_ring = true,
        .disabled = item->disabled, .fade = item->disabled ? 0.5f : 0, .checked = current);
    if (item->icon) vv_icon(ui, id, item->icon, 16, t->dimmed);
    const VividId words = VV_NODE(ui, id, .width = VV_FLEX(1), .gap = 1);
    VividNode label = vv_line(t, item->label, t->text_size[1], t->text);
    label.ellipsis = true;
    vivid_node(ui, words, label);
    if (item->detail) {
        VividNode detail = vv_line(t, item->detail, t->text_size[0], t->dimmed);
        detail.ellipsis = true;
        vivid_node(ui, words, detail);
    }
    if (keys) vivid_node(ui, id, vv_line(t, keys, t->text_size[1], t->dimmed));
}

static void note(Vivid *ui, VividId list, const char *text) {
    const VividTheme *t = vivid_theme(ui);
    VividNode n = vv_line(t, text, t->text_size[1], t->dimmed);
    n.pad = (VividEdges){8, 10, 8, 10};
    n.wrap = n.rigid = true;
    vivid_node(ui, list, n);
}

VividId vivid_spotlight(Vivid *ui, VividId parent, VividSpotlight p) {
    if (!p.open) return VV_NONE;
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, "Spotlight");
    const VvShut shut = {VV_WIRE(key, p), false};
    const Spot made = {.wire = shut.wire};
    VvShut *held = vivid_copy(ui, &shut, sizeof(shut));
    Spot *s = vivid_copy(ui, &made, sizeof(made));
    State *now = state(ui, key);
    if (!held || !s || !now) return VV_NONE;
    if (!p.items) p.count = 0;
    const char *hint = p.placeholder ? p.placeholder : "Type a command";
    VividNode scrim = vv_scrim(ui, parent, held, 0.45f);
    scrim.align = VV_CENTER;
    scrim.pad = (VividEdges){fminf(80, ui->height * 0.12f), 24, 24, 24};
    const VividId behind = vivid_node(ui, parent, scrim);
    VividNode n = {
        .role = VV_DIALOG, .label = hint, .id = vivid_subkey(key, "panel"), .width = 560, .max_height = 460,
        .fill = t->surface, .radius = vv_corner(t, VV_MD), .border = 1, .outline = t->border, .shadow = 32,
        .shadow_y = 8, .shade = VV_RGBA(0x000000, 0.35f), .hit = VV_HIT_BLOCK, .align = VV_STRETCH,
        .clip = true, .focusable = true, .tab_index = VV_KEEP_FOCUS, .no_ring = true,
    };
    VV_PLACE(n, p);
    const VividId box = vivid_node(ui, behind, n);
    const VividId head = VV_NODE(ui, box, .flow = VV_ROW, .align = VV_CENTER, .height = 48, .rigid = true,
        .pad = {0, 0, 0, 14}, .borders = {0, 0, 1, 0}, .outline = t->border);
    vv_icon(ui, head, "search", 18, t->dimmed);
    const VvWire typed = {.key = vivid_subkey(key, "search"), .on = search, .context = s};
    const VividEditor *editor = vv_entry(ui, head, &typed, (VvEntry){.label = hint, .placeholder = hint,
        .text = t->text_size[2], .pad = 10, .autofocus = true, .options = {.limit = 1024}});
    const size_t total = editor ? filter(ui, &p, vivid_editor_text(editor), s) : 0;
    if (now->at >= s->count || s->rows[now->at].disabled) now->at = s->count ? move(s, s->count - 1, 1) : 0;
    const VividId list = VV_NODE(ui, box, .role = VV_SCROLL, .id = vivid_subkey(key, "list"),
        .keep_scroll = true, .padding = 6, .gap = 2, .align = VV_STRETCH);
    if (!s->count) note(ui, list, p.empty ? p.empty : "No commands");
    const char *group = NULL;
    for (size_t i = 0; i < s->count; ++i) {
        if (s->rows[i].group && (!group || strcmp(group, s->rows[i].group)))
            vv_heading(ui, list, s->rows[i].group);
        group = s->rows[i].group;
        row(ui, list, s, i, i == now->at);
        if (i == now->at && now->scroll) vivid_reveal(ui, vivid_indexkey(vivid_subkey(key, "row"), i));
    }
    if (total > s->count)
        note(ui, list, vivid_format(ui, "%zu more. Type to narrow the list.", total - s->count));
    now->scroll = false;
    return VV_NONE;
}
