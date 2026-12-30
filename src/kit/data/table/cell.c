#include "table.h"

static float least(const VividColumn *c) { return c->min_width > 0 ? c->min_width : 60; }

VividEdges vv_cell_pad(const VividTheme *t, VividScale step) {
    static const VividEdges pads[] = {{5, 8, 5, 8}, {8, 12, 8, 12}, {10, 14, 10, 14},
        {13, 16, 13, 16}, {16, 20, 16, 20}};
    (void)t;
    if (step == VV_SCALE_NONE) return (VividEdges){0};
    return pads[vv_step(step, VV_SM)];
}

VividNode vv_cell(const VividTheme *t, const VividColumn *c, float width, VividEdges pad) {
    VividNode n = {.role = VV_TABLE_CELL, .flow = VV_ROW, .align = VV_CENTER, .justify = c->align, .gap = 6,
        .pad = pad, .min_width = least(c), .clip = true};
    (void)t;
    if (!(width > 0)) width = c->width;
    if (width > 0) {
        n.width = fmaxf(width, c->min_width > 0 ? c->min_width : 1);
        n.min_width = 0;
        n.rigid = true;
    } else n.width = VV_FLEX(c->weight > 0.01f ? c->weight : 1);
    return n;
}

float vv_columns_width(const VividColumn *columns, const float *widths, size_t count) {
    float total = 0;
    for (size_t i = 0; i < count; ++i) {
        const VividColumn *c = &columns[i];
        const float width = widths && widths[i] > 0 ? widths[i] : c->width;
        total += width > 0 ? fmaxf(width, c->min_width > 0 ? c->min_width : 1) : least(c);
    }
    return total;
}

VividId vv_table_sheet(Vivid *ui, VividId parent, VividKey key, float width, bool grow) {
    const VividId scroll = VV_NODE(ui, parent, .id = vivid_subkey(key, "sheet"), .role = VV_SCROLL,
        .keep_scroll = true, .scroll_across = true, .width = VV_FILL,
        .height = grow ? VV_FILL : 0, .align = VV_STRETCH);
    return VV_NODE(ui, scroll, .width = VV_FILL, .min_width = width,
        .height = grow ? VV_FILL : 0, .align = VV_STRETCH);
}
