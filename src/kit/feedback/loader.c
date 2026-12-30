#include "../kit.h"
#include <vivid/kit/feedback.h>

enum { ITEMS = 3 };
typedef struct { VividLoaderKind kind; float unit; VividColor ink; } Look;

static float wide(const Look *l) { return l->kind == VV_LOADER_BARS ? l->unit * 0.6f : l->unit; }
static float high(const Look *l) { return l->kind == VV_LOADER_DOTS ? l->unit : l->unit * 2.4f; }

static float pulse(float at) {
    const float s = sinf(at * 6.2831853f);
    return 0.25f + 0.75f * ((s * s * s + s) / 2 + 1) / 2;
}

static void paint(Vivid *ui, VividRect r, void *context) {
    const Look *l = context;
    const VividRect seen = vv_paint_clip(ui);
    if (r.x >= seen.x + seen.w || r.y >= seen.y + seen.h || r.x + r.w <= seen.x || r.y + r.h <= seen.y)
        return;
    const float turn = vivid_cycle(ui, 0.9f);
    if (l->kind == VV_LOADER_RING) {
        const float side = fminf(r.w, r.h), width = fmaxf(1.5f, side / 9), radius = side / 2;
        const VividPoint center = {r.x + r.w / 2, r.y + r.h / 2};
        vivid_draw_arc(ui, center, radius, width, 0, 360, vivid_alpha(l->ink, l->ink.a * 0.25f));
        vivid_draw_arc(ui, center, radius, width, turn * 360, 90, l->ink);
        return;
    }
    const float w = wide(l), h = high(l), gap = l->unit * 0.6f;
    for (int i = 0; i < ITEMS; ++i) {
        const float at = turn + (float)i / ITEMS;
        vivid_draw_rect(ui, (VividRect){r.x + (float)i * (w + gap), r.y, w, h},
            vivid_alpha(l->ink, l->ink.a * pulse(at)), w / 2);
    }
}

VividId vivid_loader(Vivid *ui, VividId parent, VividLoader p) {
    static const float units[] = {6, 8, 10, 13, 16};
    VividColor color = vv_solid(vivid_theme(ui), p.color);
    if (vv_unset(p.color)) vv_button_inside(ui, parent, &color);
    const Look look = {p.kind, units[vv_step(p.size, VV_MD)], color};
    const float w = wide(&look), h = high(&look);
    VividNode n = {
        .role = VV_PROGRESS, .label = p.label ? p.label : "Loading", .height = h, .rigid = true,
        .width = p.kind == VV_LOADER_RING ? h : w * ITEMS + look.unit * 0.6f * (ITEMS - 1),
        .paint = paint, .paint_context = vivid_copy(ui, &look, sizeof(look)),
    };
    if (!n.paint_context) return VV_NONE;
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.tooltip);
    VV_PLACE(n, p);
    return vivid_node(ui, parent, n);
}
