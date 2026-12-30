#include "../surface/surface.h"
#include <vivid/kit/shell.h>

static VividId place(Vivid *ui, VividId parent, VividNode n, const char *key,
                     VividKey id, const char *tooltip) {
    if (key || id || tooltip) n.id = vv_kit_key(ui, parent, key, id, tooltip);
    return vivid_node(ui, parent, n);
}
#define PLACED(n, p) (place(ui, parent, (n), (p).key, (p).id, (p).tooltip))

static float room(const VividTheme *t, VividScale step) { return step ? vv_space(t, step, VV_MD) : 0; }

VividId vivid_container(Vivid *ui, VividId parent, VividContainer p) {
    static const float widths[] = {540, 720, 960, 1140, 1320};
    const VividTheme *t = vivid_theme(ui);
    const float side = vv_space(t, p.padding, VV_MD);
    VividNode n = {.width = VV_FILL, .max_width = p.fluid ? 0 : widths[vv_step(p.size, VV_MD)],
        .align = VV_STRETCH, .gap = room(t, p.gap), .pad = {0, side, 0, side}};
    VV_PLACE(n, p);
    if (!p.fluid && n.margin.left == 0 && n.margin.right == 0) n.margin.left = n.margin.right = VV_PUSH;
    return PLACED(n, p);
}

VividId vivid_center(Vivid *ui, VividId parent, VividCenter p) {
    const float size = p.hug ? 0 : VV_FILL;
    VividNode n = {.width = size, .height = size, .align = VV_CENTER, .justify = VV_CENTER,
        .gap = room(vivid_theme(ui), p.gap)};
    VV_PLACE(n, p);
    return PLACED(n, p);
}

VividId vivid_group(Vivid *ui, VividId parent, VividGroup p) {
    const float gap = vv_space(vivid_theme(ui), p.gap, VV_MD);
    VividNode n = {.flow = VV_ROW, .gap = gap, .align = vv_aligned(p.align, VV_CENTER),
        .justify = p.justify, .wrap = !p.no_wrap};
    if (p.equal) { n.flow = VV_GRID; n.rows = 1; n.wrap = false; }
    VV_PLACE(n, p);
    return PLACED(n, p);
}

VividId vivid_stack(Vivid *ui, VividId parent, VividStack p) {
    VividNode n = {.gap = vv_space(vivid_theme(ui), p.gap, VV_MD), .align = vv_aligned(p.align, VV_STRETCH),
        .justify = p.justify};
    VV_PLACE(n, p);
    return PLACED(n, p);
}

VividId vivid_simplegrid(Vivid *ui, VividId parent, VividSimpleGrid p) {
    const VividTheme *t = vivid_theme(ui);
    const unsigned steps[] = {p.columns, p.sm, p.md, p.lg, p.xl};
    unsigned at = vv_step(vivid_breakpoint(ui), VV_XS);
    while (at && !steps[at]) --at;
    VividNode n = {.flow = VV_GRID, .columns = steps[at] ? steps[at] : 1, .gap = vv_space(t, p.gap, VV_MD),
        .row_gap = room(t, p.row_gap)};
    VV_PLACE(n, p);
    return PLACED(n, p);
}

VividId vivid_space(Vivid *ui, VividId parent, VividSpace p) {
    const float size = room(vivid_theme(ui), p.size);
    const bool across = parent && parent <= ui->count && ui->nodes[parent].desc.flow == VV_ROW;
    VividNode n = {.rigid = size > 0};
    *(across ? &n.width : &n.height) = size > 0 ? size : p.size || p.width != 0 || p.height != 0 ||
        p.grow > 0 ? 0 : VV_FILL;
    VV_PLACE(n, p);
    return PLACED(n, p);
}
