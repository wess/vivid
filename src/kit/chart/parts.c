#include "chart.h"

static void key_mark(Vivid *ui, VividId parent, VividColor color, float width, float height) {
    VV_NODE(ui, parent, .width = width, .height = height, .rigid = true,
        .radius = fminf(3, height / 2), .fill = color);
}

void vv_chart_legend(Vivid *ui, VividId parent, const VvEntryRow *rows, size_t count, bool column) {
    const VividTheme *t = vivid_theme(ui);
    const VividId list = VV_NODE(ui, parent, .role = VV_LIST, .flow = column ? VV_COLUMN : VV_ROW,
        .wrap = !column, .row_gap = 6, .column_gap = 16,
        .align = column ? VV_STRETCH : VV_CENTER, .rigid = true);
    for (size_t i = 0; i < count; ++i) {
        const VividId row = VV_NODE(ui, list, .role = VV_LIST_ITEM, .flow = VV_ROW,
            .gap = 6, .align = VV_CENTER);
        key_mark(ui, row, rows[i].color, 10, 10);
        VividNode name = vv_line(t, rows[i].name ? rows[i].name : "", 12, t->dimmed);
        name.ellipsis = true;
        name.width = column ? VV_FLEX(1) : 0;
        vivid_node(ui, row, name);
        if (rows[i].value) {
            VividNode value = vv_line(t, rows[i].value, 12, t->text);
            value.weight = 500;
            value.rigid = true;
            value.margin = (VividEdges){0, 0, 0, 8};
            vivid_node(ui, row, value);
        }
        if (rows[i].extra) {
            VividNode extra = vv_line(t, rows[i].extra, 12, t->dimmed);
            extra.width = 38;
            extra.rigid = true;
            extra.text_align = VV_TEXT_END;
            vivid_node(ui, row, extra);
        }
    }
}

void vv_chart_nothing(Vivid *ui, VividId canvas, const char *text) {
    const VividTheme *t = vivid_theme(ui);
    const VividId box = VV_NODE(ui, canvas, .absolute = true, .width_fraction = 1, .height_fraction = 1,
        .align = VV_CENTER, .justify = VV_CENTER, .hit = VV_HIT_NONE);
    vivid_node(ui, box, vv_line(t, text ? text : "No data", 13, t->dimmed));
}

VividId vv_chart_stage(Vivid *ui, VividId parent, const VvWire *wire, VvStage s, const VvEntryRow *rows,
                       size_t count, VividPaint paint, VividHandler handler, void *context) {
    s.box.gap = 10;
    s.box.align = VV_STRETCH;
    s.box.fade = wire->disabled ? 0.5f : 0;
    if (s.box.width == 0) s.box.width = VV_FILL;
    if (s.box.height == 0) s.box.height = s.height;
    const VividId root = vivid_node(ui, parent, s.box);
    const VividId canvas = VV_NODE(ui, root, .role = VV_CANVAS, .id = wire->key,
        .label = s.label ? s.label : "Chart", .height = VV_FLEX(1), .min_height = 24, .no_ring = true,
        .disabled = wire->disabled, .focusable = s.hover && s.any, .handler = s.hover &&
        s.any ? handler : NULL, .context = s.hover && s.any ? context : NULL, .paint = s.any ? paint : NULL,
        .paint_context = s.any ? context : NULL, .cursor = wire->action ||
        wire->on ? VV_CURSOR_POINTER : VV_CURSOR_ARROW);
    vv_chart_ring(ui, canvas, wire->key);
    if (!s.any) vv_chart_nothing(ui, canvas, s.empty);
    if (s.legend && s.any) vv_chart_legend(ui, root, rows, count, false);
    return canvas;
}

void vv_chart_ring(Vivid *ui, VividId canvas, VividKey key) {
    VividRect r;
    if (!vivid_key_focused(ui, key) || !vivid_focus_visible(ui) || !vivid_rect(ui, key, &r)) return;
    VV_NODE(ui, canvas, .absolute = true, .rigid = true, .x = -6, .y = -6, .width = r.w + 12,
        .height = r.h + 12, .radius = 8, .border = 2,
        .outline = vivid_theme(ui)->primary, .hit = VV_HIT_NONE);
}

void vv_chart_note(Vivid *ui, VividId canvas, VividRole role, const char *text) {
    VV_NODE(ui, canvas, .role = role, .label = text, .absolute = true, .hit = VV_HIT_NONE);
}

void vv_chart_tip(Vivid *ui, VividId canvas, VividKey key, VividRect area, VividAnchor anchor,
                  const char *title, const VvEntryRow *rows, size_t count) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey mark = vivid_subkey(key, "spot");
    VV_NODE(ui, canvas, .id = mark, .absolute = true, .x = area.x, .y = area.y, .width = area.w,
        .height = area.h, .rigid = true, .hit = VV_HIT_NONE);
    VividNode n = vv_panel(ui, canvas, vivid_subkey(key, "tip"));
    n.role = VV_TOOLTIP;
    n.hit = VV_HIT_NONE;
    n.focusable = false;
    n.anchor = anchor;
    n.anchor_to = mark;
    n.anchor_gap = 8;
    n.pad = VV_XY(10, 7);
    n.gap = 4;
    n.shadow = 10;
    n.max_width = 320;
    const VividId panel = vivid_node(ui, canvas, n);
    if (title && *title) {
        VividNode head = vv_line(t, title, 12, t->dimmed);
        head.ellipsis = true;
        vivid_node(ui, panel, head);
    }
    enum { MOST = 12 };
    for (size_t i = 0; i < count && i < MOST; ++i) {
        const VividId row = VV_NODE(ui, panel, .flow = VV_ROW, .gap = 6, .align = VV_CENTER);
        if (rows[i].color.a > 0) key_mark(ui, row, rows[i].color, 10, 3);
        VividNode name = vv_line(t, rows[i].name ? rows[i].name : "", 12, t->dimmed);
        name.width = VV_FLEX(1);
        name.ellipsis = true;
        if (rows[i].name) vivid_node(ui, row, name);
        VividNode value = vv_line(t, rows[i].value, 12, t->text);
        value.weight = 600;
        value.rigid = true;
        if (rows[i].name) value.margin = (VividEdges){0, 0, 0, 10};
        vivid_node(ui, row, value);
    }
    if (count > MOST)
        vivid_node(ui, panel, vv_line(t, vivid_format(ui, "%zu more", count - MOST), 12, t->dimmed));
}
