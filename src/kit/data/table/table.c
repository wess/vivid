#include "table.h"

static void caption(Vivid *ui, VividId parent, const VividTheme *t, const char *text, VividEdges pad) {
    VividNode n = vv_line(t, text, t->text_size[0], t->dimmed);
    n.wrap = true;
    n.text_align = VV_TEXT_CENTER;
    vivid_node(ui, VV_NODE(ui, parent, .pad = pad, .align = VV_STRETCH), n);
}

VividId vivid_table(Vivid *ui, VividId parent, VividTable p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.caption ? p.caption : "table");
    const float size = vv_letters(t, p.size, VV_SM), radius = vv_corner(t, VV_SCALE_AUTO);
    const VividEdges pad = vv_cell_pad(t, p.gap);
    if (!p.columns) p.column_count = 0;
    if (!p.cells || !p.column_count || p.rows > SIZE_MAX / p.column_count) p.rows = 0;
    VividNode n = {.id = key, .role = VV_TABLE, .width = VV_FILL, .label = p.caption, .align = VV_STRETCH};
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    if (id == VV_NONE) return id;
    if (p.caption && p.caption_top) caption(ui, id, t, p.caption, (VividEdges){0, 12, 8, 12});
    const VividId box = VV_NODE(ui, id, .align = VV_STRETCH, .border = p.border, .outline = t->border,
        .radius = p.border ? radius : 0, .clip = p.border, .padding = p.border ? 1 : 0);
    const VividId sheet = vv_table_sheet(ui, box, key,
        vv_columns_width(p.columns, NULL, p.column_count), false);
    const VividKey rows = vivid_subkey(key, "row");
    for (size_t r = 0; r <= p.rows; ++r) {
        const bool head = r == 0, last = r == p.rows;
        const VividKey name = vivid_indexkey(rows, r);
        const bool lit = !head && p.hover && vivid_key_hovered(ui, name);
        VividNode line = {.id = name, .role = VV_TABLE_ROW, .flow = VV_ROW, .align = VV_STRETCH,
            .outline = t->border, .borders = {.bottom = last && p.border ? 0 : 1}};
        if (lit) line.fill = t->hover;
        else if (p.striped && !head && r % 2 == 0) line.fill = vivid_alpha(t->hover, t->hover.a * 0.6f);
        const VividId row = vivid_node(ui, sheet, line);
        if (row == VV_NONE) break;
        for (size_t c = 0; c < p.column_count; ++c) {
            VividNode cell = vv_cell(t, &p.columns[c], 0, pad);
            if (p.column_lines && c + 1 < p.column_count) {
                cell.borders.right = 1;
                cell.outline = t->border;
            }
            const VividId at = vivid_node(ui, row, cell);
            const char *text = head ? p.columns[c].title : p.cells[(r - 1) * p.column_count + c];
            VividNode label = vv_line(t, text, size, head ? t->dimmed : t->text);
            label.wrap = true;
            if (head) label.weight = 600;
            label.text_align = p.columns[c].align == VV_ALIGN_END ? VV_TEXT_END : p.columns[c].align ==
                VV_CENTER ? VV_TEXT_CENTER : VV_TEXT_START;
            vivid_node(ui, at, label);
        }
    }
    if (p.caption && !p.caption_top) caption(ui, id, t, p.caption, (VividEdges){8, 12, 0, 12});
    return id;
}
