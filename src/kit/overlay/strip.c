#include "strip.h"

#include "../nav/rove.h"

typedef struct { VvStrip strip; VvRove rove; } Row;
typedef struct { size_t at; bool first; } Open;

static Open *opened(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "open"), sizeof(Open), NULL);
}

VividKey vv_strip_key(VividKey key, size_t i) { return vivid_indexkey(vivid_subkey(key, "label"), i); }

static void show(Vivid *ui, VividKey key, size_t i, bool first) {
    VvMenuState *s = vv_menu_state(ui, key);
    Open *o = opened(ui, key);
    if (!s || !o) return;
    vv_menu_open(s);
    *o = (Open){i, first};
    ui->dirty = true;
}

void vv_strip_open(Vivid *ui, VividKey key, size_t i, bool menu) {
    const VividId id = vv_lookup(ui, vv_strip_key(key, i));
    if (!id || !vv_focusable(&ui->nodes[id])) return;
    if (menu) show(ui, key, i, true);
    else vv_focus(ui, id, true);
}

static bool beside(Vivid *ui, const VividEvent *e, void *context) {
    const Row *r = context;
    const VvStrip *p = &r->strip;
    VvMenuState *s = vv_menu_state(ui, p->wire.key);
    Open *o = opened(ui, p->wire.key);
    if (!s || !o || e->kind != VV_KEY_DOWN || (e->keyboard != VV_LEFT && e->keyboard != VV_RIGHT))
        return false;
    size_t at = o->at < p->count ? o->at : 0;
    for (size_t tries = 1; tries < p->count; ++tries) {
        at = e->keyboard == VV_LEFT ? (at ? at : p->count) - 1 : (at + 1) % p->count;
        if (p->items[at].disabled || !vv_menu_label(&p->items[at])) continue;
        s->open = false;
        vv_strip_open(ui, p->wire.key, at, p->items[at].count > 0);
        if (!s->open) break;
        s->next = &p->items[at];
        vv_menu_first(s, s->next->items, s->next->count);
        o->first = false;
        break;
    }
    return true;
}

static bool label(Vivid *ui, const VividEvent *e, void *context) {
    const Row *r = context;
    const VvStrip *p = &r->strip;
    VvMenuState *s = vv_menu_state(ui, p->wire.key);
    Open *o = opened(ui, p->wire.key);
    const size_t at = (size_t)e->index;
    if (!s || !o || at >= p->count) return false;
    const VividMenuItem *item = &p->items[at];
    if (e->kind == VV_HOVER && e->value > 0 && s->open && o->at != at && item->count) {
        show(ui, p->wire.key, at, false);
        return true;
    }
    if (e->kind == VV_KEY_DOWN && item->count && (e->keyboard == VV_DOWN || e->keyboard == VV_UP)) {
        show(ui, p->wire.key, at, true);
        return true;
    }
    if (e->kind == VV_KEY_DOWN && (e->keyboard == VV_ENTER || e->keyboard == VV_SPACE) && item->count) {
        show(ui, p->wire.key, at, true);
        return true;
    }
    if (e->kind != VV_PRESS) return vv_rove_key(ui, &r->rove, e);
    if (!item->count) vv_menu_run(ui, &p->wire, item);
    else if (s->open && o->at == at) s->open = false;
    else show(ui, p->wire.key, at, false);
    return true;
}

static bool holds(const VividMenuItem *item, unsigned action, unsigned depth) {
    if (!action || !depth) return false;
    if (item->action == action) return true;
    for (size_t i = 0; item->items && i < item->count; ++i)
        if (holds(&item->items[i], action, depth - 1)) return true;
    return false;
}

int64_t vv_strip_letter(const VividMenuItem *item, uint64_t *used) {
    const char *text = vv_menu_label(item);
    for (size_t at = 0; text && text[at]; ++at) {
        const char c = text[at] >= 'A' && text[at] <= 'Z' ? (char)(text[at] + 32) : text[at];
        const int bit = c >= 'a' && c <= 'z' ? c - 'a' : c >= '0' && c <= '9' ? 26 + c - '0' : -1;
        if (bit < 0 || (*used & UINT64_C(1) << bit)) continue;
        *used |= UINT64_C(1) << bit;
        return (int64_t)at;
    }
    return -1;
}

VividId vv_strip(Vivid *ui, VividId parent, VividNode box, VvStrip p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = p.wire.key;
    VvMenuState *s = vv_menu_state(ui, key);
    Open *o = opened(ui, key);
    if (!s || !o) return VV_NONE;
    p.items = vv_items(ui, p.items, &p.count, VV_MENU_DEPTH);
    if (p.wire.disabled || o->at >= p.count) s->open = false;
    Row made = {p, vv_rove(ui, p.count)};
    p.count = made.strip.count = made.rove.count;
    for (size_t i = 0; i < p.count; ++i) made.rove.keys[i] = vv_strip_key(key, i);
    Row *row = vivid_copy(ui, &made, sizeof(made));
    box.role = VV_MENU_LIST;
    box.id = key;
    box.flow = VV_ROW;
    box.align = VV_CENTER;
    box.gap = p.gap;
    const VividId bar = vivid_node(ui, parent, box);
    const size_t stop = vv_rove_stop(ui, &made.rove, 0);
    uint64_t used = 0;
    for (size_t i = 0; row && i < p.count; ++i) {
        const VividMenuItem *item = &p.items[i];
        const char *text = vv_menu_label(item);
        if (!text) continue;
        const VividKey own = made.rove.keys[i];
        const bool open = s->open && o->at == i, over = vivid_key_hovered(ui, own),
            disabled = p.wire.disabled || item->disabled;
        const bool lit = holds(item, p.active, VV_MENU_DEPTH);
        const VividColor ink = lit ? vv_surface(t, (VividColor){0}, VV_LIGHT).ink : t->text;
        const VividId id = VV_NODE(ui, bar, .role = VV_MENU_ITEM, .label = text, .id = own,
            .index = (int64_t)i, .flow = VV_ROW, .align = VV_CENTER, .gap = 4, .height = p.height,
            .pad = {0, p.pad, 0, p.pad}, .radius = vv_corner(t, VV_SCALE_AUTO),
            .fill = lit ? vv_soft(t, (VividColor){0}) : open || (over && !disabled) ? t->hover :
            (VividColor){0}, .rigid = true, .handler = label, .context = row, .focusable = true,
            .disabled = disabled, .fade = disabled ? 0.5f : 0, .checked = lit,
            .tab_index = over ? VV_KEEP_FOCUS : i == stop ? 0 : -1, .ring = t->primary);
        if (item->icon) vv_icon(ui, id, item->icon, p.text + 1, lit ? ink : t->dimmed);
        VividNode line = vv_line(t, text, p.text, ink);
        const int64_t letter = p.letters ? vv_strip_letter(item, &used) : -1;
        const VividSpan under = {.start = (size_t)letter, .end = (size_t)letter + 1, .underline = true};
        if (letter >= 0) { line.spans = &under; line.span_count = 1; }
        vivid_node(ui, id, line);
        if (p.chevrons && item->count) vv_icon(ui, id, open ? "chevron-up" : "chevron-down", 12, t->dimmed);
    }
    if (!s->open || !row) return bar;
    const VividMenuItem *item = &p.items[o->at];
    if (o->first) { vv_menu_first(s, item->items, item->count); o->first = false; }
    vv_menu_panels(ui, bar, s, (VvMenuPanel){.wire = p.wire, .items = item->items, .count = item->count,
        .size = p.size, .anchor_to = vv_strip_key(key, o->at), .gap = 4, .keys = beside, .context = row});
    return bar;
}
