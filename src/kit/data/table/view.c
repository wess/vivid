#include "table.h"

typedef struct {
    const VividTableView *p;
    const VividTheme *theme;
    const VvTable *table;
    const VvTableState *state;
    float size, height, end;
    VividEdges pad;
    bool focused;
} Rows;

static void drop(void *state) {
    VvTableState *s = state;
    vv_order_free(&s->order);
    vivid_rows_free(&s->own);
    free(s->widths);
}

VvTableState *vv_table_state(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "table"), sizeof(VvTableState), drop);
}

static int compare(const void *how, size_t a, size_t b) {
    const Rows *r = how;
    const int sort = r->state->sort;
    const size_t column = (size_t)(sort < 0 ? -sort : sort) - 1;
    const int way = r->p->compare(a, b, column, r->p->data);
    return sort > 0 ? (way > 0) - (way < 0) : (way < 0) - (way > 0);
}

static uint64_t name(size_t shown, void *data) {
    return vv_order_at(&((const Rows *)data)->state->order, shown);
}

static void row(Vivid *ui, VividId parent, size_t shown, void *data) {
    const Rows *r = data;
    const VividTableView *p = r->p;
    const VividTheme *t = r->theme;
    const size_t at = vv_order_at(&r->state->order, shown);
    const VividKey key = vivid_indexkey(vivid_subkey(r->table->wire.key, "line"), at);
    const bool on = p->select != VV_SELECT_NONE && vivid_rows_has(r->table->selection, at);
    const bool lit = (p->hover || p->select != VV_SELECT_NONE) && !p->disabled && vivid_key_hovered(ui, key);
    VividNode n = {.id = key, .flow = VV_ROW, .align = VV_STRETCH, .height = r->height, .outline = t->border,
                   .borders = {.bottom = 1}, .handler = vv_table_row, .context = (void *)(uintptr_t)r->table,
                   .index = (int64_t)shown, .checked = on, .rigid = true};
    if (on) n.fill = vv_soft(t, VV_ACCENT);
    else if (lit) n.fill = t->hover;
    else if (p->striped && shown % 2) n.fill = vivid_alpha(t->hover, t->hover.a * 0.6f);
    const VividId line = vivid_node(ui, parent, n);
    for (size_t c = 0; c < p->column_count && line != VV_NONE; ++c) {
        VividNode cell = vv_cell(t, &p->columns[c], r->state->widths[c], (VividEdges){0,
            r->pad.right + (c + 1 == p->column_count ? r->end : 0), 0, r->pad.left});
        if (p->column_lines && c + 1 < p->column_count) { cell.borders.right = 1; cell.outline = t->border; }
        const VividId box = vivid_node(ui, line, cell);
        if (box == VV_NONE || (p->cell && p->cell(ui, box, at, c, p->data))) continue;
        VividNode text = vv_line(t, p->text ? p->text(ui, at, c, p->data) : NULL, r->size, t->text);
        text.ellipsis = true;
        vivid_node(ui, box, text);
    }
    if (r->focused && !r->state->header && r->state->cursor == at)
        VV_NODE(ui, line, .absolute = true, .width_fraction = 1, .height_fraction = 1, .border = 2,
            .outline = t->primary, .radius = 2, .hit = VV_HIT_NONE);
}

static bool begin(Vivid *ui, VvTableState *s, const VividTableView *p, const VvTable *t) {
    if (!s->begun) s->cursor = s->anchor = SIZE_MAX;
    if (!s->begun || s->given != p->sort) s->sort = s->given = p->sort;
    s->begun = true;
    if (s->columns != p->column_count) {
        float *widths = calloc(p->column_count ? p->column_count : 1, sizeof(*widths));
        if (!widths) return false;
        free(s->widths);
        s->widths = widths;
        s->columns = p->column_count;
    }
    const uint64_t at = (uint64_t)llabs((long long)s->sort);
    if (at > p->column_count) s->sort = 0;
    if (s->header > p->column_count) s->header = 0;
    if (t->selection->count && t->selection->ranges[t->selection->count - 1].end > p->rows)
        vivid_rows_set(t->selection, p->rows, SIZE_MAX, false);
    if (s->cursor >= p->rows) s->cursor = SIZE_MAX;
    if (s->anchor >= p->rows) s->anchor = SIZE_MAX;
    (void)ui;
    return true;
}

static void aim(VvRollState *roll, const VvTableState *s, size_t rows, bool sorted) {
    if (!roll) return;
    if (sorted) roll->begun = false;
    if (!roll->goal.live || !roll->goal.data) return;
    roll->goal.row = vv_order_find(&s->order, roll->goal.row < rows ? roll->goal.row : rows - 1);
    roll->goal.live = roll->goal.row != SIZE_MAX;
    roll->goal.data = false;
}

VividId vivid_tableview(Vivid *ui, VividId parent, VividTableView p) {
    const VividTheme *theme = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "tableview");
    VvTableState *s = vv_table_state(ui, key);
    if (!p.columns || p.column_count > 4096) p.column_count = 0;
    if (!s) return VV_NONE;
    VvTable made = {.wire = VV_WIRE(key, p), .select = p.select,
        .selection = p.selection ? p.selection : &s->own, .rows = p.rows, .column_count = p.column_count,
        .columns = p.column_count ? vivid_copy(ui, p.columns, p.column_count * sizeof(*p.columns)) : NULL};
    if (!begin(ui, s, &p, &made) || (p.column_count && !made.columns)) return VV_NONE;
    const VvTable *t = vivid_copy(ui, &made, sizeof(made));
    if (!t) return VV_NONE;

    const float size = vv_letters(theme, p.size, VV_SM);
    const VividEdges pad = vv_cell_pad(theme, p.size);
    const bool focused = vivid_key_focused(ui, key) && ui->focus_visible;
    Rows rows = {&p, theme, t, s, size,
        p.row_height > 0 ? p.row_height : ceilf(size * 1.3f + pad.top + pad.bottom + 1), 0, pad, focused};
    const int before = s->order.sort;
    vv_order(&s->order, (VvOrderBy){.count = p.rows, .sort = p.compare ? s->sort : 0, .revision = p.revision,
        .compare = compare, .how = &rows});

    VividNode n = {.id = key, .role = VV_TABLE, .width = VV_FILL, .label = p.label, .align = VV_STRETCH,
        .focusable = true, .ring = theme->primary, .no_ring = focused && (s->header || s->cursor != SIZE_MAX),
        .disabled = p.disabled, .fade = p.disabled ? 0.5f : 0, .handler = vv_table_event,
        .context = (void *)(uintptr_t)t};
    if (p.border) {
        n.border = 1;
        n.outline = theme->border;
        n.radius = vv_corner(theme, VV_SCALE_AUTO);
        n.clip = true;
        n.padding = 1;
    }
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    if (id == VV_NONE) return id;
    const bool grows = n.height != 0 || n.grow > 0, scrolls = grows || n.max_height > 0;
    const VividId sheet = vv_table_sheet(ui, id, key, vv_columns_width(p.columns, s->widths, p.column_count),
        grows);
    rows.end = scrolls ? 6 : 0;
    vv_table_head(ui, sheet, t, s, p.columns, size, pad, rows.end, p.column_lines);
    if (!p.rows) {
        const VividId box = VV_NODE(ui, sheet, .align = VV_STRETCH, .grow = grows);
        if (p.none) p.none(ui, box, p.data);
        else vv_nothing(ui, box, p.empty ? p.empty : "No data");
        return id;
    }
    const VividKey view = vivid_subkey(key, "rows"), across = vivid_subkey(key, "sheet");
    if (!scrolls) {
        const VividId body = VV_NODE(ui, sheet, .id = view, .align = VV_STRETCH);
        const VividKey names = vivid_subkey(view, "row");
        for (size_t i = 0; i < p.rows && body != VV_NONE; ++i) {
            const VividId box = VV_NODE(ui, body, .id = vivid_indexkey(names, name(i, &rows)),
                .role = VV_TABLE_ROW, .align = VV_STRETCH);
            if (box == VV_NONE) break;
            row(ui, box, i, &rows);
        }
        return id;
    }
    aim(vv_roll_state(ui, key), s, p.rows, before != s->order.sort);
    VividNode body = {.width = VV_FILL, .grow = grows};
    if (!grows) body.max_height = fmaxf(rows.height, n.max_height - rows.height - 2 * n.padding);
    vv_roll(ui, sheet, body, (VvRoll){.wire = made.wire, .view = view, .count = p.rows, .row = row,
        .identify = name, .data = &rows, .height = rows.height, .role = VV_TABLE_ROW,
        .inset = fmaxf(0, vivid_scroll_limit(ui, across).x - vivid_scroll_offset(ui, across).x)});
    return id;
}
