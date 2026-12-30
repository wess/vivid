#include "filter.h"

static void want(VvFilter *f, unsigned step, VvBounds b) {
    VvStep *s = &f->steps[step];
    s->uses++;
    s->need = vv_bounds_join(s->need, vv_bounds_overlap(b, s->part));
}

static int pixels(float v) { return (int)vv_clamp(v, -1e6f, 1e6f); }

static void inputs(VvFilter *f, const VvStep *s) {
    const VvBounds n = s->need;
    VvBounds from = n;
    switch (s->tag) {
        case VV_FE_FLOOD: case VV_FE_IMAGE: case VV_FE_TURBULENCE: case VV_FE_MERGE: return;
        case VV_FE_MERGE_NODE: if (s->on) want(f, s->on, n); break;
        case VV_FE_BLEND: case VV_FE_COMPOSITE: want(f, s->on, n); break;
        case VV_FE_BLUR: from = vv_bounds_grow(n, s->v[0] * 3 + 3, s->v[1] * 3 + 3); break;
        case VV_FE_OFFSET: from = vv_bounds_shift(n, -pixels(s->v[0]), -pixels(s->v[1])); break;
        case VV_FE_SHADOW:
            from = vv_bounds_grow(vv_bounds_shift(n, -pixels(s->v[0]), -pixels(s->v[1])),
                s->v[2] * 3 + 3, s->v[3] * 3 + 3);
            from = vv_bounds_join(from, n);
            break;
        case VV_FE_MORPHOLOGY: from = vv_bounds_grow(n, s->v[0] + 1, s->v[1] + 1); break;
        case VV_FE_CONVOLVE: {
            unsigned across;
            const unsigned down = vv_fe_order(f, s->node, &across);
            const bool wrap = vv_is(vv_svg_get(f->c->doc, s->node, VV_AT_EDGE_MODE), "wrap");
            from = wrap ? f->whole : vv_bounds_grow(n, (float)across, (float)down);
            break;
        }
        case VV_FE_DISPLACE:
            want(f, s->on, n);
            from = vv_bounds_grow(n, fabsf(s->v[0]) / 2 + 1, fabsf(s->v[1]) / 2 + 1);
            break;
        case VV_FE_DIFFUSE: case VV_FE_SPECULAR: from = vv_bounds_grow(n, 2, 2); break;
        case VV_FE_TILE: from = f->steps[s->from].tile; break;
        default: break;
    }
    want(f, s->from, vv_bounds_overlap(from, f->whole));
}

VvBounds vv_fe_need(VvFilter *f, VvBounds shown) {
    shown = vv_bounds_overlap(shown, f->whole);
    f->reach = shown;
    if (shown.right <= shown.left) return shown;
    want(f, f->count - 1, shown);
    for (unsigned i = f->count; i-- > 0;) {
        const VvStep *s = &f->steps[i];
        if (!s->uses) continue;
        f->reach = vv_bounds_join(f->reach, s->need);
        if (i) inputs(f, s);
    }
    while ((int64_t)vv_wide(f->reach) * vv_high(f->reach) > VV_FILTER_AREA) {
        VvBounds r = f->reach;
        r.left += (shown.left - r.left + 1) / 2;
        r.top += (shown.top - r.top + 1) / 2;
        r.right -= (r.right - shown.right + 1) / 2;
        r.bottom -= (r.bottom - shown.bottom + 1) / 2;
        if (!memcmp(&r, &f->reach, sizeof(r))) break;
        f->reach = r;
    }
    return vv_bounds_overlap(f->steps[0].need, f->reach);
}
