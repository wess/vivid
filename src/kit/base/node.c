#include "../kit.h"

VividNode vv_line(const VividTheme *t, const char *text, float size, VividColor ink) {
    return (VividNode){.role = VV_LABEL, .text = text, .font = vv_face(t), .font_size = size,
                       .line_height = 1.3f, .ink = ink};
}

VividNode vv_panel(Vivid *ui, VividId parent, VividKey key) {
    const VividTheme *t = vivid_theme(ui);
    return (VividNode){
        .id = key, .layer = vv_above(ui, parent, VV_LAYER_POPUP), .fill = t->surface, .border = 1,
        .outline = t->border, .radius = vv_corner(t, VV_SCALE_AUTO), .shadow = 14, .shadow_y = 5,
        .spread = -3, .shade = VV_RGBA(0x000000, t->dark ? 0.45f : 0.14f), .hit = VV_HIT_BLOCK,
        .focusable = true, .tab_index = VV_KEEP_FOCUS, .no_ring = true, .anchor_gap = 4, .align = VV_STRETCH,
    };
}

VvMetrics vv_metrics(VividScale step) {
    static const VvMetrics all[] = {{30, 14, 12}, {36, 18, 14}, {42, 22, 16}, {50, 26, 18}, {60, 32, 20}};
    return all[vv_step(step, VV_SM)];
}

typedef struct { VividColor ink; float size; float turn; } Arc;

static void paint(Vivid *ui, VividRect r, void *context) {
    const Arc *a = context;
    const float width = fmaxf(1.5f, a->size / 9);
    const VividPoint center = {r.x + r.w / 2, r.y + r.h / 2};
    vivid_draw_arc(ui, center, a->size / 2, width, 0, 360, vivid_alpha(a->ink, a->ink.a * 0.25f));
    vivid_draw_arc(ui, center, a->size / 2, width, a->turn * 360, 90, a->ink);
}

VividId vv_spinner(Vivid *ui, VividId parent, VividKey key, float size, VividColor ink) {
    (void)key;
    const Arc arc = {ink, size, vivid_cycle(ui, 0.9f)};
    return VV_NODE(ui, parent, .role = VV_PROGRESS, .width = size, .height = size, .rigid = true,
                   .paint = paint, .paint_context = vivid_copy(ui, &arc, sizeof(arc)));
}
