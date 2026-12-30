#include "table.h"

void vv_table_sort(Vivid *ui, const VvTable *t, VvTableState *s, size_t column) {
    if (column >= t->column_count || !t->columns[column].sortable) return;
    const int name = (int)column + 1;
    s->sort = s->sort == name ? -name : s->sort == -name ? 0 : name;
    ui->dirty = true;
    VvWire wire = t->wire;
    wire.index = (int64_t)column;
    vv_send(ui, &wire, (VividEvent){.kind = VV_PRESS, .value = (float)s->sort});
}

static VividKey head_key(const VvTable *t, size_t column) {
    return vivid_indexkey(vivid_subkey(t->wire.key, "head"), column);
}

void vv_table_resize(Vivid *ui, const VvTable *t, VvTableState *s, size_t column, float width) {
    if (column >= t->column_count || column >= s->columns) return;
    const VividColumn *c = &t->columns[column];
    if (width > 0) width = roundf(vv_clamp(width, c->min_width > 0 ? c->min_width : 60, 10000));
    if (s->widths[column] == width) return;
    VividRect r;
    for (size_t i = 0; i < column && width > 0; ++i)
        if (!(s->widths[i] > 0) && vivid_rect(ui, head_key(t, i), &r)) s->widths[i] = r.w;
    s->widths[column] = width;
    ui->dirty = true;
    VvWire wire = t->wire;
    wire.index = (int64_t)column;
    vv_send(ui, &wire, (VividEvent){.kind = VV_DRAG, .value = width});
}

static bool sort(Vivid *ui, const VividEvent *e, void *context) {
    const VvTable *t = context;
    VvTableState *s = vv_table_state(ui, t->wire.key);
    if (e->kind != VV_PRESS || !s || e->index < 0) return false;
    vv_table_sort(ui, t, s, (size_t)e->index);
    return true;
}

static bool grip(Vivid *ui, const VividEvent *e, void *context) {
    const VvTable *t = context;
    VvTableState *s = vv_table_state(ui, t->wire.key);
    VividRect r;
    const size_t c = (size_t)e->index;
    if (!s || !vivid_rect(ui, head_key(t, c), &r)) return false;
    if (e->kind == VV_POINTER_DOWN && e->button == VV_PRIMARY) {
        s->from = e->x - r.w;
        if (e->clicks == 2) vv_table_resize(ui, t, s, c, 0);
    } else if (e->kind == VV_DRAG) vv_table_resize(ui, t, s, c, fmaxf(e->x - s->from, 1));
    return e->kind == VV_POINTER_DOWN || e->kind == VV_DRAG ||
        e->kind == VV_POINTER_UP || e->kind == VV_PRESS;
}

static void handle(Vivid *ui, VividId cell, const VvTable *t, size_t c) {
    const VividTheme *theme = vivid_theme(ui);
    const VividKey key = vivid_indexkey(vivid_subkey(t->wire.key, "grip"), c);
    const bool lit = vivid_key_hovered(ui, key) || ui->capture == key;
    const VividId id = VV_NODE(ui, cell, .id = key, .role = VV_SEPARATOR, .label = "Resize column",
        .absolute = true, .x_fraction = 1, .width = 9, .height_fraction = 1, .focusable = true,
        .tab_index = VV_KEEP_FOCUS, .no_ring = true, .cursor = VV_CURSOR_COLUMN, .handler = grip,
        .context = (void *)(uintptr_t)t, .index = (int64_t)c, .listen = VV_LISTEN(VV_DRAG));
    if (lit)
        VV_NODE(ui, id, .absolute = true, .x = 7, .width = 2, .height_fraction = 1, .fill = theme->primary);
}

void vv_table_head(Vivid *ui, VividId parent, const VvTable *t, const VvTableState *s,
                   const VividColumn *columns, float size, VividEdges pad, float end, bool lines) {
    const VividTheme *theme = vivid_theme(ui);
    const bool focused = vivid_key_focused(ui, t->wire.key) && ui->focus_visible;
    const VividId row = VV_NODE(ui, parent, .role = VV_TABLE_ROW, .flow = VV_ROW, .align = VV_STRETCH,
        .rigid = true, .height = ceilf(size * 1.3f + pad.top + pad.bottom + 1), .fill = theme->surface,
        .outline = theme->border, .borders = {.bottom = 1});
    for (size_t c = 0; c < t->column_count && row != VV_NONE; ++c) {
        if (c + 1 == t->column_count) pad.right += end;
        const VividKey key = head_key(t, c);
        const int name = (int)c + 1, way = s->sort == name ? 1 : s->sort == -name ? -1 : 0;
        const bool lit = columns[c].sortable && vivid_key_hovered(ui, key),
            at = focused && s->header == c + 1;
        VividNode n = vv_cell(theme, &columns[c], s->widths[c], (VividEdges){0});
        n.align = VV_STRETCH;
        n.id = key;
        n.label = way ? vivid_format(ui, "%s, sorted %s", columns[c].title ? columns[c].title : "",
            way > 0 ? "ascending" : "descending")
                      : columns[c].title;
        n.outline = at ? theme->primary : theme->border;
        n.borders.right = lines && c + 1 < t->column_count;
        if (at) { n.border = 2; n.borders.right = 0; }
        if (lit) n.fill = theme->hover;
        if (columns[c].sortable && !t->wire.disabled) {
            n.focusable = true;
            n.tab_index = VV_KEEP_FOCUS;
            n.no_ring = true;
            n.handler = sort;
            n.context = (void *)(uintptr_t)t;
            n.index = (int64_t)c;
        }
        const VividId box = vivid_node(ui, row, n);
        const VividId cell = VV_NODE(ui, box, .flow = VV_ROW, .align = VV_CENTER, .justify = columns[c].align,
            .gap = 6, .pad = pad, .width = VV_FLEX(1));
        VividNode title = vv_line(theme, columns[c].title, size, way || at ? theme->text : theme->dimmed);
        title.weight = 600;
        title.ellipsis = true;
        vivid_node(ui, cell, title);
        if (columns[c].sortable) {
            const VividId mark = VV_NODE(ui, cell, .width = 13, .height = 13, .rigid = true);
            if (way || lit || at)
                vv_icon(ui, mark, way > 0 ? "arrow-up" : way < 0 ? "arrow-down" : "chevrons-up-down", 13,
                    way ? theme->primary : theme->dimmed);
        }
        if (!columns[c].fixed && !t->wire.disabled) handle(ui, box, t, c);
    }
}
