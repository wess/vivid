#include "svg.h"

static VvInk kept(const VvSvg *c, VvInk ink, const VvStyle *s) {
    if (ink.kind == VV_INK_CONTEXT_FILL) return c->context ? c->context->fill : (VvInk){0};
    if (ink.kind == VV_INK_CONTEXT_STROKE) return c->context ? c->context->stroke : (VvInk){0};
    if (ink.kind == VV_INK_CURRENT || (ink.kind == VV_INK_LINK && ink.spare == VV_INK_CURRENT))
        ink.color = s->color;
    ink.color.a = 1;
    return ink;
}

VvContext vv_svg_context(const VvSvg *c, const VvStyle *s, VvMatrix m, const VividRect *box) {
    return (VvContext){.fill = kept(c, s->fill, s), .stroke = kept(c, s->stroke, s), .matrix = m,
        .across = s->across, .down = s->down, .box = box ? *box : (VividRect){0}, .boxed = box != NULL};
}

bool vv_svg_borrowed(VvSvg *c, VvInkKind kind, const VvStyle *s, float alpha, VvSource *out) {
    const VvContext *k = c->context;
    if (!k) return false;
    const VvInk ink = kind == VV_INK_CONTEXT_FILL ? k->fill : k->stroke;
    VvStyle own = *s;
    own.color = ink.color;
    own.matrix = k->matrix;
    own.across = k->across;
    own.down = k->down;
    return vv_svg_source(c, &ink, &own, alpha, k->boxed ? &k->box : NULL, out);
}
