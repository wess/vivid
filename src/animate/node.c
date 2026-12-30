#include "animate.h"

static bool has(const VividPose *p, VividProp prop) {
    return p && (unsigned)prop < VV_PROPS && (p->set >> prop & 1);
}

float vivid_pose_value(const VividPose *p, VividProp prop, float fallback) {
    return has(p, prop) ? p->values[prop] : fallback;
}

VividColor vivid_pose_color(const VividPose *p, VividProp prop, VividColor fallback) {
    return has(p, prop) && prop >= VV_PROP_FILL ? p->colors[prop - VV_PROP_FILL] : fallback;
}

void vivid_pose(VividNode *n, const VividPose *p) {
    if (!n || !p) return;
    float *const sizes[VV_PROPS] = {
        [VV_PROP_WIDTH] = &n->width, [VV_PROP_HEIGHT] = &n->height, [VV_PROP_PAD_TOP] = &n->pad.top,
        [VV_PROP_PAD_RIGHT] = &n->pad.right, [VV_PROP_PAD_BOTTOM] = &n->pad.bottom,
        [VV_PROP_PAD_LEFT] = &n->pad.left, [VV_PROP_RADIUS] = &n->radius, [VV_PROP_BORDER] = &n->border,
        [VV_PROP_GAP] = &n->gap, [VV_PROP_FONT_SIZE] = &n->font_size,
    };
    float *const places[VV_PROPS] = {
        [VV_PROP_X] = &n->shift.x, [VV_PROP_Y] = &n->shift.y, [VV_PROP_MARGIN_TOP] = &n->margin.top,
        [VV_PROP_MARGIN_RIGHT] = &n->margin.right, [VV_PROP_MARGIN_BOTTOM] = &n->margin.bottom,
        [VV_PROP_MARGIN_LEFT] = &n->margin.left, [VV_PROP_TURN] = &n->turn,
    };
    for (unsigned i = 0; i < VV_PROPS; ++i) {
        if (!has(p, (VividProp)i)) continue;
        if (sizes[i]) *sizes[i] = fmaxf(i == VV_PROP_WIDTH || i == VV_PROP_HEIGHT ? 0.01f : 0, p->values[i]);
        if (places[i]) *places[i] = p->values[i];
    }
    if (has(p, VV_PROP_OPACITY)) n->fade = 1 - vv_clamp(p->values[VV_PROP_OPACITY], 0, 1);
    n->fill = vivid_pose_color(p, VV_PROP_FILL, n->fill);
    n->ink = vivid_pose_color(p, VV_PROP_INK, n->ink);
    n->outline = vivid_pose_color(p, VV_PROP_OUTLINE, n->outline);
}
