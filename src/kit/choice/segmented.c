#include "choice.h"

typedef struct {
    const VvGroup *group;
    float at, radius;
    VividColor fill;
} Slide;

static void highlight(Vivid *ui, VividRect bounds, void *context) {
    const Slide *s = context;
    const float whole = floorf(s->at), part = s->at - whole;
    VividRect a, b;
    if (!vivid_rect(ui, vv_choice_key(s->group, (size_t)whole), &a)) return;
    if (part <= 0 || !vivid_rect(ui, vv_choice_key(s->group, (size_t)whole + 1), &b)) b = a;
    const VividRect r = {a.x + (b.x - a.x) * part, a.y, a.w + (b.w - a.w) * part, a.h};
    (void)bounds;
    vivid_draw_quad(ui, (VividQuad){.rect = {r.x, r.y + 1, r.w, r.h}, .fill = VV_RGBA(0x000000, 0.18f),
        .radius = s->radius, .blur = 3});
    vivid_draw_rect(ui, r, s->fill, s->radius);
}

VividId vivid_segmentedcontrol(Vivid *ui, VividId parent, VividSegmentedControl p) {
    const VividTheme *t = vivid_theme(ui);
    const VvMetrics m = vv_metrics(p.size);
    const float radius = vv_corner(t, p.radius);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "Segments");
    VvGroup *g = vv_choice_group(ui, (VvGroup){.wire = VV_WIRE(key, p), .options = p.options,
        .count = p.count, .selected = p.selected});
    if (!g) return VV_NONE;
    const VividColor black = {0, 0, 0, 1};
    VividNode n = {
        .id = key, .label = p.label, .flow = VV_ROW, .align = VV_STRETCH, .gap = 2, .padding = 3,
        .height = m.height, .radius = radius ? radius + 2 : 0, .fade = p.disabled ? 0.5f : 0,
        .rigid = !p.full, .width = p.full ? VV_FILL : 0,
        .fill = t->dark ? vivid_mix(t->surface, black, 0.35f) : vivid_mix(t->surface, t->text, 0.07f),
    };
    if (g->selected >= 0) {
        const float at = vivid_tween(ui, vivid_subkey(key, "highlight"), (float)g->selected,
            0.18f, VV_EASE_OUT_CUBIC);
        const Slide made = {g, vv_clamp(at, 0, (float)(g->count - 1)), radius,
            t->dark ? vivid_mix(t->surface, t->text, 0.18f) : t->surface};
        n.paint = highlight;
        n.paint_context = vivid_copy(ui, &made, sizeof(made));
        if (!n.paint_context) return VV_NONE;
    }
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    for (size_t i = 0; i < g->count; ++i) {
        const VividOption *o = &g->options[i];
        VividNode s = vv_choice_node(g, i, VV_RADIO);
        const VividColor ink = s.checked || (!s.disabled && vivid_key_hovered(ui, s.id)) ? t->text :
            t->dimmed;
        s.flow = VV_ROW;
        s.align = s.justify = VV_CENTER;
        s.gap = 6;
        s.pad = VV_XY(m.pad - 6, 0);
        s.radius = radius;
        s.ring = t->primary;
        s.fade = o->disabled && !p.disabled ? 0.5f : 0;
        s.width = p.full ? VV_FILL : 0;
        const VividId segment = vivid_node(ui, id, s);
        vv_icon(ui, segment, o->icon, m.text + 1, ink);
        if (!o->label) continue;
        VividNode label = vv_line(t, o->label, m.text, ink);
        label.weight = 500;
        label.ellipsis = true;
        vivid_node(ui, segment, label);
    }
    return id;
}
