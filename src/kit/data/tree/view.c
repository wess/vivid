#include "tree.h"

typedef struct {
    const VividTreeView *p;
    const VividTheme *theme;
    const VvTree *tree;
    const VvTreeState *state;
    float size, height;
} Rows;

static uint64_t name(size_t i, void *data) { return ((const Rows *)data)->state->rows[i].id; }

static void guides(Vivid *ui, VividId line, const VividTheme *t, unsigned depth, float indent) {
    for (unsigned i = 0; i < depth; ++i)
        VV_NODE(ui, line, .absolute = true, .x = 6 + (float)i * 16 + 7.5f - indent, .width = 1,
            .height_fraction = 1, .fill = t->border, .hit = VV_HIT_NONE);
}

static void row(Vivid *ui, VividId parent, size_t i, void *data) {
    const Rows *s = data;
    const VividTheme *t = s->theme;
    const VvTreeRow *r = &s->state->rows[i];
    VividTreeNode node = {0};
    if (!s->p->child(ui, r->from, r->index, &node, s->p->data)) return;
    const VividKey key = vivid_indexkey(vivid_subkey(s->tree->wire.key, "line"), r->id);
    const bool on = s->p->selected == r->id, lit = !node.disabled && !s->p->disabled &&
        vivid_key_hovered(ui, key);
    void *context = (void *)(uintptr_t)s->tree;
    const float indent = 6 + (float)(r->depth < 40 ? r->depth : 40) * 16;
    const VividId line = VV_NODE(ui, parent, .id = key, .role = VV_TREE_ITEM, .label = node.label,
        .flow = VV_ROW, .align = VV_CENTER, .gap = 6, .height = s->height,
        .pad = {0, s->tree->scrolls ? 16 : 8, 0, indent}, .radius = vv_corner(t, VV_SCALE_AUTO),
        .fill = on ? vv_soft(t, VV_ACCENT) : lit ? t->hover : (VividColor){0}, .checked = on,
        .handler = vv_tree_row, .context = context, .index = (int64_t)i, .fade = node.disabled ? 0.5f : 0);
    if (line == VV_NONE) return;
    if (s->p->lines) guides(ui, line, t, r->depth < 40 ? r->depth : 40, indent);
    const VividId turn = VV_NODE(ui, line, .width = 16, .height_fraction = 1, .rigid = true,
        .align = VV_CENTER, .justify = VV_CENTER, .handler = r->branch ? vv_tree_chevron : NULL,
        .context = context, .index = (int64_t)i);
    if (node.loading) vv_spinner(ui, turn, 0, 12, t->dimmed);
    else if (r->branch) vv_icon(ui, turn, r->open ? "chevron-down" : "chevron-right", 14, t->dimmed);
    vv_icon(ui, line, node.icon, s->size + 2, on ? t->primary : t->dimmed);
    const VividId words = VV_NODE(ui, line, .width = VV_FLEX(1));
    VividNode label = vv_line(t, node.label, s->size, t->text);
    label.ellipsis = true;
    vivid_node(ui, words, label);
    if (node.detail) vivid_node(ui, line, vv_line(t, node.detail, s->size * 0.86f, t->dimmed));
}

bool vivid_treeview_show(Vivid *ui, VividKey key, VividKey node, VividShow how) {
    const VvTreeState *s = ui && key ? vv_tree_state(ui, key) : NULL;
    const size_t row = s ? vv_tree_find(s, node) : SIZE_MAX;
    if (row == SIZE_MAX) return false;
    vv_roll_show(ui, key, row, how);
    vivid_reveal(ui, vivid_indexkey(vivid_subkey(key, "line"), node));
    return true;
}

VividId vivid_treeview(Vivid *ui, VividId parent, VividTreeView p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "treeview");
    VvTreeState *s = vv_tree_state(ui, key);
    if (!s) return VV_NONE;
    VividKeys *open = p.open ? p.open : &s->own;
    if (p.child) vv_tree_read(ui, s, &p, open);
    else s->count = 0;

    VividNode n = {.id = key, .role = VV_TREE, .width = VV_FILL, .label = p.label, .align = VV_STRETCH,
        .focusable = true, .ring = t->primary, .radius = vv_corner(t, VV_SCALE_AUTO), .disabled = p.disabled,
        .fade = p.disabled ? 0.5f : 0, .handler = vv_tree_event};
    VV_PLACE(n, p);
    const bool grows = n.height != 0 || n.grow > 0, scrolls = grows || n.max_height > 0;
    const VvTree made = {VV_WIRE(key, p), open, p.selected, p.expanded, scrolls};
    n.context = vivid_copy(ui, &made, sizeof(made));
    const VividId id = vivid_node(ui, parent, n);
    if (id == VV_NONE || !n.context) return id;
    if (!s->count) {
        vv_nothing(ui, id, p.empty ? p.empty : "Nothing to show");
        return id;
    }
    const float size = vv_letters(t, p.size, VV_SM);
    Rows rows = {&p, t, n.context, s, size, ceilf(size * 1.3f) + 8};
    if (!scrolls) {
        const VividId body = VV_NODE(ui, id, .align = VV_STRETCH);
        for (size_t i = 0; i < s->count && body != VV_NONE && !ui->overflow; ++i) row(ui, body, i, &rows);
        return id;
    }
    VividNode body = {.width = VV_FILL, .grow = grows, .max_height = grows ? 0 : n.max_height};
    vv_roll(ui, id, body, (VvRoll){.wire = made.wire, .view = vivid_subkey(key, "rows"), .count = s->count,
        .row = row, .identify = name, .data = &rows, .height = rows.height, .role = VV_GROUP});
    return id;
}
