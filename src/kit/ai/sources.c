#include "ai.h"
#include "../nav/rove.h"

typedef struct { VvWire wire; VvRove rove; const char *location; } Row;

static bool press(Vivid *ui, const VividEvent *e, void *context) {
    const Row *r = context;
    if (e->kind == VV_PRESS) {
        VvWire wire = r->wire;
        wire.index = e->index;
        vv_send(ui, &wire, (VividEvent){.kind = VV_PRESS, .text = r->location, .modifiers = e->modifiers});
        return true;
    }
    if (e->kind != VV_KEY_DOWN) return false;
    VividEvent along = *e;
    if (e->keyboard == VV_UP || e->keyboard == VV_DOWN)
        along.keyboard = e->keyboard == VV_UP ? VV_LEFT : VV_RIGHT;
    return vv_rove_key(ui, &r->rove, &along);
}

static void line(Vivid *ui, VividId parent, const VividTheme *t, const char *text,
                 float size, VividColor ink) {
    if (!text || !*text) return;
    VividNode n = vv_line(t, text, size, ink);
    n.wrap = true;
    vivid_node(ui, parent, n);
}

static void source(Vivid *ui, VividId parent, const VividSources *p, const Row *made, size_t i,
                   size_t stop, float size) {
    const VividTheme *t = vivid_theme(ui);
    const VividSource *s = &p->sources[i];
    const bool live = p->action || p->on;
    const VividColor quiet = vv_ink(t, VV_DIMMED);
    VividNode n = {.role = VV_LIST_ITEM, .label = s->title ? s->title : s->location, .flow = VV_ROW,
        .align = VV_START, .gap = 8, .pad = {6, 8, 6, 8}, .radius = fminf(vv_corner(t, VV_SM), 12),
        .border = 1, .outline = t->border};
    if (live) {
        Row *row = vivid_copy(ui, made, sizeof(*made));
        if (!row) return;
        row->location = s->location ? vivid_copy(ui, s->location, strlen(s->location) + 1) : NULL;
        n.id = made->rove.keys[i];
        n.focusable = true;
        n.tab_index = i == stop ? 0 : -1;
        n.disabled = p->disabled;
        n.ring = t->primary;
        n.handler = press;
        n.context = row;
        n.index = (int64_t)i;
        n.cursor = p->disabled ? VV_CURSOR_AUTO : VV_CURSOR_POINTER;
        if (!p->disabled && vivid_key_hovered(ui, n.id)) n.fill = vivid_alpha(t->hover, 0.5f);
    }
    const VividId row = vivid_node(ui, parent, n);
    VividNode number = vv_line(t, vivid_format(ui, "%zu", i + 1), size, quiet);
    number.min_width = size * 1.4f;
    number.rigid = true;
    vivid_node(ui, row, number);
    const VividId words = VV_NODE(ui, row, .width = VV_FLEX(1), .gap = 1, .align = VV_STRETCH);
    line(ui, words, t, s->title, size, t->text);
    line(ui, words, t, s->location, size, quiet);
    if (!p->excerpts || !s->excerpt || !*s->excerpt) return;
    const VividId quote = VV_NODE(ui, words, .margin = {4, 0, 0, 0}, .pad = {0, 0, 0, 8}, .borders = {0, 0, 0,
        2}, .outline = t->border);
    line(ui, quote, t, s->excerpt, size, quiet);
}

VividId vivid_sources(Vivid *ui, VividId parent, VividSources p) {
    const VividTheme *t = vivid_theme(ui);
    const float size = vv_letters(t, p.size, VV_XS);
    const VividKey key = VV_KEYED(ui, parent, p, p.title ? p.title : "Sources");
    if (!p.sources) p.count = 0;
    Row made = {VV_WIRE(key, p), vv_rove(ui, p.count), NULL};
    for (size_t i = 0; i < made.rove.count; ++i)
        made.rove.keys[i] = vivid_indexkey(vivid_subkey(key, "source"), i);
    VividNode n = {.id = key, .role = VV_LIST, .label = p.title ? p.title : "Sources", .gap = 4,
        .align = VV_STRETCH, .fade = p.disabled ? 0.5f : 0};
    VV_PLACE(n, p);
    const VividId list = vivid_node(ui, parent, n);
    if (p.title) {
        const VividId head = VV_NODE(ui, list, .flow = VV_ROW, .align = VV_CENTER, .gap = 6);
        vv_icon(ui, head, "book-open", size + 2, t->dimmed);
        vivid_node(ui, head, vv_line(t, p.title, size, t->dimmed));
    }
    const size_t stop = vv_rove_stop(ui, &made.rove, 0);
    for (size_t i = 0; i < made.rove.count; ++i) source(ui, list, &p, &made, i, stop, size);
    return list;
}
