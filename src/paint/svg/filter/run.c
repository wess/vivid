#include "filter.h"

static bool take(VvFilter *f, unsigned from, bool alpha, bool linear, VvStage *out) {
    VvStep *s = &f->steps[from];
    *out = (VvStage){0};
    if (s->uses > 1) { if (!vv_stage_copy(f, &s->out, out)) return false; }
    else { *out = s->out; s->out = (VvStage){0}; }
    if (s->uses) s->uses--;
    if (!out->layer.pixels) return vv_stage_open(f, out);
    if (alpha) {
        const VvBounds t = out->layer.touched;
        if (!vv_stage_spend(f, t, 1)) return false;
        for (int y = t.top; y < t.bottom; ++y) {
            uint32_t *row = vv_layer_at(&out->layer, t.left, y);
            for (int i = 0; i < vv_wide(t); ++i) row[i] &= 0xff000000;
        }
    }
    return vv_stage_space(f, out, linear);
}

static bool shadow(VvFilter *f, const VvStep *s, VvStage *out) {
    VvStage above = {0}, blurred = {0};
    bool ok = take(f, s->from, s->alpha, s->linear, &above) && vv_stage_copy(f, &above, &blurred) &&
        vv_fe_blur(f, &blurred, s->v[2], s->v[3]) && vv_fe_tint(f, &s->glow, &blurred) &&
        vv_fe_shift(f, &blurred, (int)vv_clamp(s->v[0], -1e6f, 1e6f), (int)vv_clamp(s->v[1], -1e6f, 1e6f),
        out) && vv_fe_over(f, &above, out);
    vv_stage_close(f, &above);
    vv_stage_close(f, &blurred);
    return ok;
}

static bool change(VvFilter *f, const VvStep *s, VvStage *out) {
    const bool on = s->tag == VV_FE_BLEND || s->tag == VV_FE_COMPOSITE || s->tag == VV_FE_MERGE_NODE;
    if (!on) {
        if (!take(f, s->from, s->alpha, s->linear, out)) return false;
        if (s->tag == VV_FE_BLUR) return vv_fe_blur(f, out, s->v[0], s->v[1]);
        if (s->tag == VV_FE_MATRIX) return vv_fe_matrix(f, s, out);
        if (s->tag == VV_FE_TRANSFER) return vv_fe_transfer(f, s, out);
        return vv_fe_morph(f, out, s->v[0], s->v[1], vv_is(vv_svg_get(f->c->doc, s->node, VV_AT_OPERATOR),
            "dilate"));
    }
    if (s->tag == VV_FE_MERGE_NODE && !s->on) return take(f, s->from, s->alpha, s->linear, out);
    VvStage top = {0};
    bool ok = take(f, s->on, s->below, s->linear, out) && take(f, s->from, s->alpha, s->linear, &top);
    if (ok) ok = s->tag == VV_FE_MERGE_NODE ? vv_fe_over(f, &top, out) :
                 s->tag == VV_FE_BLEND ? vv_fe_blend(f, s, &top, out) : vv_fe_composite(f, s, &top, out);
    vv_stage_close(f, &top);
    return ok;
}

static bool fill(VvFilter *f, const VvStep *s, VvStage *out) {
    VvStage from = {0}, map = {0};
    const bool own = s->tag == VV_FE_CONVOLVE;
    const bool space = own ? s->linear : f->steps[s->from].out.linear && !s->alpha;
    bool ok = take(f, s->from, s->alpha, space, &from);
    if (ok) switch (s->tag) {
        case VV_FE_OFFSET:
            ok = vv_fe_shift(f, &from, (int)vv_clamp(s->v[0], -1e6f, 1e6f),
                (int)vv_clamp(s->v[1], -1e6f, 1e6f), out);
            break;
        case VV_FE_TILE: ok = vv_fe_tile(f, &from, f->steps[s->from].tile, out); break;
        case VV_FE_CONVOLVE: ok = vv_fe_convolve(f, s, &from, out); break;
        case VV_FE_DISPLACE:
            ok = take(f, s->on, s->below, s->linear, &map) && vv_fe_displace(f, s, &from, &map, out);
        break;
        default: ok = vv_fe_light(f, s, &from, out); break;
    }
    vv_stage_close(f, &from);
    vv_stage_close(f, &map);
    return ok;
}

static bool one(VvFilter *f, const VvStep *s, VvStage *out) {
    switch (s->tag) {
        case VV_FE_FLOOD: return vv_stage_open(f, out) && vv_fe_flood(f, &s->glow, out);
        case VV_FE_IMAGE: return vv_fe_image(f, s, out);
        case VV_FE_TURBULENCE: return vv_fe_noise(f, s, out);
        case VV_FE_MERGE: return vv_stage_open(f, out);
        case VV_FE_SHADOW: return shadow(f, s, out);
        case VV_FE_OFFSET: case VV_FE_TILE: case VV_FE_CONVOLVE: case VV_FE_DISPLACE:
        case VV_FE_DIFFUSE: case VV_FE_SPECULAR: return fill(f, s, out);
        default: return change(f, s, out);
    }
}

bool vv_fe_run(VvFilter *f, VvStage *s) {
    bool ok = true;
    f->steps[0].out = *s;
    for (unsigned i = 1; i < f->count && ok; ++i) {
        VvStep *step = &f->steps[i];
        if (!step->uses) continue;
        VvStage out = {0};
        ok = one(f, step, &out);
        if (ok) vv_stage_crop(f, &out.layer, step->part);
        step->out = out;
    }
    VvStep *last = &f->steps[f->count - 1];
    ok = ok && vv_stage_space(f, &last->out, false);
    *s = ok ? last->out : (VvStage){0};
    if (ok) last->out = (VvStage){0};
    for (unsigned i = 0; i < f->count; ++i) vv_stage_close(f, &f->steps[i].out);
    return ok;
}
