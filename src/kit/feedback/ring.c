#include "part.h"

typedef struct { const VvPart *parts; size_t count; float thickness; bool round; VividColor track; } Ring;

static VividPoint around(VividPoint center, float radius, float share) {
    const float turn = share * 6.2831853f;
    return (VividPoint){center.x + sinf(turn) * radius, center.y - cosf(turn) * radius};
}

static void paint(Vivid *ui, VividRect r, void *context) {
    const Ring *g = context;
    const float side = fminf(r.w, r.h), width = fminf(g->thickness, side / 2), radius = side / 2;
    const VividPoint center = {r.x + r.w / 2, r.y + r.h / 2};
    if (!(side > 0)) return;
    vivid_draw_arc(ui, center, radius, width, 0, 360, g->track);
    float at = 0;
    for (size_t i = 0; i < g->count; ++i) {
        const VvPart *p = &g->parts[i];
        vivid_draw_arc(ui, center, radius, width, at * 360, p->share * 360, p->color);
        at += p->share;
    }
    if (!g->round || !g->count || at >= 0.9999f) return;
    const float middle = radius - width / 2;
    vivid_draw_circle(ui, around(center, middle, 0), width / 2, g->parts[0].color);
    vivid_draw_circle(ui, around(center, middle, at), width / 2, g->parts[g->count - 1].color);
}

VividId vivid_ringprogress(Vivid *ui, VividId parent, VividRingProgress p) {
    const VividTheme *t = vivid_theme(ui);
    const float size = p.size > 0 ? p.size : 80;
    Ring ring = {.count = p.part_count, .thickness = p.thickness > 0 ? p.thickness : size / 10,
        .round = p.round, .track = t->palette[t->dark ? VV_HUE_DARK : VV_HUE_GRAY][t->dark ? 4 : 2]};
    ring.parts = vv_parts(ui, p.parts, &ring.count, p.value, p.color);
    float total = 0;
    for (size_t i = 0; i < ring.count; ++i) total += ring.parts[i].share;
    const char *text = p.label ? p.label : vivid_format(ui, "%d%%", (int)roundf(total * 100));
    VividNode n = {
        .role = VV_PROGRESS, .label = p.label && *p.label ? p.label : p.tooltip, .progress = total,
        .width = size, .height = size, .rigid = true, .align = VV_CENTER, .justify = VV_CENTER,
        .paint = paint, .paint_context = vivid_copy(ui, &ring, sizeof(ring)),
    };
    if (!n.paint_context) return VV_NONE;
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.tooltip);
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    if (text && *text) {
        VividNode word = vv_line(t, text, size * 0.22f, t->text);
        word.weight = 600;
        word.ellipsis = true;
        word.max_width = fmaxf(0, size - 2 * ring.thickness - 4);
        vivid_node(ui, id, word);
    }
    return id;
}
