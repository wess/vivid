#include "surface.h"

static const double period = 1.1, step = 1.0 / 30;

static void pulse(Vivid *ui, VividRect r, void *context) {
    const VividRect seen = vv_intersect(r, vv_paint_clip(ui));
    (void)context;
    if (seen.w > 0 && seen.h > 0 && !vivid_reduced_motion(ui)) vivid_animate_at(ui, vivid_time(ui) + step);
}

void vv_bone(Vivid *ui, VividNode *n) {
    const VividTheme *t = vivid_theme(ui);
    const VividColor color = t->dark ? vivid_mix(t->body, t->text, 0.18f) : t->palette[VV_HUE_GRAY][2];
    const float s = sinf((float)(fmod(vivid_time(ui), period) / period) * 6.2831853f);
    const float strength = vivid_reduced_motion(ui) ? 1 : 0.4f + 0.6f * ((s * s * s + s) / 2 + 1) / 2;
    n->fill = vivid_alpha(color, color.a * strength);
    n->paint = pulse;
}

VividId vivid_skeleton(Vivid *ui, VividId parent, VividSkeleton p) {
    const VividTheme *t = vivid_theme(ui);
    const bool round = p.circle > 0;
    VividNode n = {.width = round ? p.circle : VV_FILL, .height = round ? p.circle : 16, .rigid = round,
                   .radius = round ? p.circle / 2 : vv_corner(t, p.radius ? p.radius : VV_SM)};
    vv_bone(ui, &n);
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, "skeleton");
    VV_PLACE(n, p);
    return vivid_node(ui, parent, n);
}
