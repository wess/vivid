#include "filter.h"

unsigned vv_fe_numbers(const VvFilter *f, unsigned node, VvSvgName name, float *out, unsigned most) {
    const VvSlice t = vv_trim(vv_svg_get(f->c->doc, node, name));
    const char *s = t.s, *const end = vv_end(t);
    unsigned n = 0;
    if (!vv_spend(f->c->doc, 20 + (int64_t)t.n * 4)) return 0;
    while (n < most && vv_scan_to(&s, end, &out[n]) && isfinite(out[n])) n++;
    while (s < end && (*s <= ' ' || *s == ',')) s++;
    return s < end ? 0 : n;
}

float vv_fe_number(const VvFilter *f, unsigned node, VvSvgName name, float otherwise) {
    float v;
    return vv_fe_numbers(f, node, name, &v, 1) ? v : otherwise;
}

unsigned vv_fe_order(const VvFilter *f, unsigned node, unsigned *across) {
    float v[2] = {3, 3};
    const unsigned n = vv_fe_numbers(f, node, VV_AT_ORDER, v, 2);
    if (n == 1) v[1] = v[0];
    if (!(v[0] >= 1) || !(v[1] >= 1)) v[0] = v[1] = 3;
    *across = (unsigned)vv_min(v[0], 1e6f);
    return (unsigned)vv_min(v[1], 1e6f);
}

VvBounds vv_fe_pixels(VvMatrix m, VividRect area) {
    const VividRect r = vv_map_box(m, area);
    const float x = floorf(vv_clamp(r.x, -1e6f, 1e6f)), y = floorf(vv_clamp(r.y, -1e6f, 1e6f));
    return (VvBounds){(int)x, (int)y, (int)x + (int)vv_clamp(ceilf(r.w - 1e-4f), 1, 1e6f),
                      (int)y + (int)vv_clamp(ceilf(r.h - 1e-4f), 1, 1e6f)};
}

VvStep *vv_fe_add(VvFilter *f) {
    if (!vv_spend(f->c->doc, 400) || !vv_reserve((void **)&f->steps, &f->capacity, (size_t)f->count + 1,
            sizeof(*f->steps), VV_FILTER_STEPS)) return NULL;
    VvStep *step = &f->steps[f->count++];
    *step = (VvStep){.area = f->area, .part = f->whole, .tile = f->whole};
    return step;
}

static unsigned input(const VvFilter *f, unsigned node, VvSvgName name, unsigned last, bool *alpha) {
    static const char drawings[][16] = {"SourceGraphic", "BackgroundImage", "BackgroundAlpha",
        "FillPaint", "StrokePaint"};
    const VvSlice t = vv_svg_get(f->c->doc, node, name);
    if (!t.s) return last;
    *alpha = vv_is(t, "SourceAlpha");
    if (*alpha) return 0;
    for (unsigned i = 0; i < 5; ++i) if (vv_is(t, drawings[i])) return 0;
    for (unsigned i = f->count - 1; i-- > 1;) {
        const VvStep *step = &f->steps[i];
        if (!vv_spend(f->c->doc, 2)) return 0;
        if (step->named && step->name.n == t.n && (!t.n || !memcmp(step->name.s, t.s, t.n))) return i;
    }
    return last;
}

static bool region(const VvFilter *f, unsigned node, uint8_t tag, const VividRect *box,
                   bool given[4], VividRect *out) {
    const VvSvg *c = f->c;
    float v[4];
    static const VvSvgName names[] = {VV_AT_X, VV_AT_Y, VV_AT_WIDTH, VV_AT_HEIGHT};
    for (unsigned i = 0; i < 4; ++i) {
        const VvAxis axis = box ? VV_OF_ONE : i % 2 ? VV_OF_HEIGHT : VV_OF_WIDTH;
        given[i] = vv_svg_length(vv_svg_get(c->doc, node, names[i]), f->s, axis, &v[i]);
    }
    VividRect r = box && (tag == VV_FE_FLOOD || tag == VV_FE_IMAGE) ? *box : f->area;
    const VividRect in = box ? *box : (VividRect){0, 0, 1, 1};
    if (given[0]) r.x = in.x + v[0] * in.w;
    if (given[1]) r.y = in.y + v[1] * in.h;
    if (given[2]) r.w = v[2] * in.w;
    if (given[3]) r.h = v[3] * in.h;
    *out = r;
    return r.w > 0 && r.h > 0;
}

static void pair(const VvFilter *f, unsigned node, VvSvgName name, float otherwise, float ux,
                 float uy, float out[2]) {
    float v[3] = {otherwise, otherwise, 0};
    if (vv_svg_get(f->c->doc, node, name).s) {
        const unsigned n = vv_fe_numbers(f, node, name, v, 3);
        if (n == 1) v[1] = v[0];
        if (!n || n > 2) v[0] = v[1] = 0;
    }
    out[0] = v[0] * ux * f->sx;
    out[1] = v[1] * uy * f->sy;
}

static void settings(const VvFilter *f, VvStep *step, const VvStyle *own, float ux, float uy) {
    const unsigned node = step->node;
    if (step->tag == VV_FE_BLUR) pair(f, node, VV_AT_DEVIATION, 0, ux, uy, step->v);
    if (step->tag == VV_FE_MORPHOLOGY) {
        pair(f, node, VV_AT_RADIUS, 1, 1, 1, step->v);
        const bool none = step->v[0] < 0 || step->v[1] < 0;
        if (none || step->v[0] == 0) step->v[0] = f->sx;
        if (none || step->v[1] == 0) step->v[1] = f->sy;
        step->v[0] *= ux;
        step->v[1] *= uy;
    }
    if (step->tag == VV_FE_SHADOW) pair(f, node, VV_AT_DEVIATION, 2, ux, uy, step->v + 2);
    if (step->tag == VV_FE_SHADOW || step->tag == VV_FE_OFFSET) {
        const float otherwise = step->tag == VV_FE_SHADOW ? 2 : 0;
        step->v[0] = vv_fe_number(f, node, VV_AT_DX, otherwise) * ux * f->sx;
        step->v[1] = vv_fe_number(f, node, VV_AT_DY, otherwise) * uy * f->sy;
    }
    if (step->tag == VV_FE_DISPLACE) {
        const float scale = vv_fe_number(f, node, VV_AT_SCALE, 0) * (ux + uy) / 2;
        step->v[0] = scale * f->sx;
        step->v[1] = scale * f->sy;
    }
    step->glow = (VvGlow){own->flood, own->flood.a * own->flood_alpha, own->flooded};
    if (step->tag == VV_FE_DIFFUSE || step->tag == VV_FE_SPECULAR) step->glow = (VvGlow){own->light, 1, true};
}

static bool merge(VvFilter *f, unsigned node, unsigned last, VvStep step) {
    unsigned on = 0;
    for (unsigned i = f->c->doc->nodes[node].first; i; i = f->c->doc->nodes[i].next) {
        VvStep *one = vv_fe_add(f);
        if (!one) return false;
        *one = step;
        one->tag = VV_FE_MERGE_NODE;
        one->from = input(f, i, VV_AT_IN, last, &one->alpha);
        one->on = on;
        on = f->count - 1;
    }
    if (on) return true;
    VvStep *one = vv_fe_add(f);
    if (one) *one = step;
    return one != NULL;
}

bool vv_fe_read(VvFilter *f, unsigned filter, const VividRect *box) {
    const VvSvgDoc *doc = f->c->doc;
    const float ux = box ? box->w : 1, uy = box ? box->h : 1;
    const VvStyle style = vv_svg_inherited(doc, filter);
    unsigned last = 0;
    for (unsigned i = doc->nodes[filter].first; i && vv_spend(doc, 100); i = doc->nodes[i].next) {
        const uint8_t tag = doc->nodes[i].tag;
        const bool known = (tag >= VV_FE_BLEND && tag <= VV_FE_TURBULENCE) && tag != VV_FE_DISTANT &&
            tag != VV_FE_POINT && tag != VV_FE_SPOT && tag != VV_FE_MERGE_NODE &&
            !(tag >= VV_FE_FUNC_A && tag <= VV_FE_FUNC_R);
        if (!known) continue;
        const VvStyle own = vv_svg_style(doc, i, &style);
        VvStep step = {.node = i, .tag = tag, .linear = !own.srgb};
        bool given[4];
        if (!region(f, i, tag, box, given, &step.area)) break;
        step.part = step.tile = vv_bounds_overlap(vv_fe_pixels(f->s->matrix, step.area), f->whole);
        settings(f, &step, &own, ux, uy);
        if (tag == VV_FE_MERGE) { if (!merge(f, i, last, step)) return false; }
        else {
            VvStep *one = vv_fe_add(f);
            if (!one) return false;
            step.from = input(f, i, VV_AT_IN, last, &step.alpha);
            step.on = input(f, i, VV_AT_IN2, last, &step.below);
            if (tag == VV_FE_OFFSET && !(given[0] || given[1] || given[2] || given[3]))
                step.tile = f->steps[step.from].tile;
            *one = step;
        }
        last = f->count - 1;
        f->steps[last].name = vv_svg_get(doc, i, VV_AT_RESULT);
        f->steps[last].named = f->steps[last].name.s != NULL;
    }
    return last > 0;
}
