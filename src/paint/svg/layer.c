#include "svg.h"

static int64_t area(VvBounds b) { return (int64_t)(b.right - b.left) * (b.bottom - b.top); }

static uint32_t *reserve(VvSvgDoc *doc, size_t bytes, size_t *room) {
    VvSpare *best = NULL;
    for (unsigned i = 0; i < VV_SVG_SPARES; ++i) {
        VvSpare *s = &doc->spares[i];
        if (s->pixels && s->room >= bytes && (!best || s->room < best->room)) best = s;
    }
    if (best) {
        uint32_t *pixels = best->pixels;
        *room = best->room;
        *best = (VvSpare){0};
        return pixels;
    }
    for (unsigned i = 0; i < VV_SVG_SPARES && bytes > *doc->memory; ++i) {
        *doc->memory += doc->spares[i].room;
        free(doc->spares[i].pixels);
        doc->spares[i] = (VvSpare){0};
    }
    uint32_t *pixels = bytes <= *doc->memory ? calloc(1, bytes) : NULL;
    if (pixels) *doc->memory -= bytes;
    vv_spend(doc, (int64_t)bytes / 32);
    *room = bytes;
    return pixels;
}

bool vv_layer_open(VvSvg *c, VvBounds box, VvLayer *layer) {
    if (c->to) box = vv_bounds_overlap(box, c->to->box);
    *layer = (VvLayer){.box = box};
    if (area(box) <= 0 || !vv_spend(c->doc, 500)) return false;
    layer->pixels = reserve(c->doc, (size_t)area(box) * 4, &layer->room);
    return layer->pixels != NULL;
}

/* Clearing only what was drawn makes a layer cost no more than its contents. */
void vv_layer_close(VvSvg *c, VvLayer *l) {
    if (!l->pixels) return;
    vv_spend(c->doc, area(l->touched) / 8);
    for (int y = l->touched.top; y < l->touched.bottom; ++y)
        memset(vv_layer_at(l, l->touched.left, y), 0, (size_t)(l->touched.right - l->touched.left) * 4);
    for (unsigned i = 0; i < VV_SVG_SPARES && l->pixels; ++i) {
        if (c->doc->spares[i].pixels) continue;
        c->doc->spares[i] = (VvSpare){l->pixels, l->room};
        l->pixels = NULL;
    }
    if (l->pixels) *c->doc->memory += l->room;
    free(l->pixels);
    l->pixels = NULL;
}

static bool cover(VvSvg *c, const VvOutline *o, bool even_odd, VvBounds box) {
    VvScratch *k = c->scratch;
    const unsigned w = (unsigned)(box.right - box.left), h = (unsigned)(box.bottom - box.top);
    return vv_reserve((void **)&k->mask, &k->mask_capacity, (size_t)w * h, 1, UINT32_MAX) &&
        vv_coverage_within(o, even_odd, c->crisp, (float)-box.left, (float)-box.top, w, h,
        k->mask, c->doc->work);
}

void vv_layer_paint(VvSvg *c, const VvOutline *o, bool even_odd, VvSource *source) {
    VividRect around;
    if (!vv_outline_bounds(o, &around)) return;
    VvLayer *l = c->to;
    const VvBounds box = vv_bounds_overlap(vv_bounds_around(around), l->box);
    if (area(box) <= 0 || !cover(c, o, even_odd, box)) return;
    const bool plain = source->kind == VV_SOURCE_SOLID;
    if (area(box) > 1 << 16 && vv_spend(c->doc, 1 << 16)) vv_gradient_table(source);
    if (!vv_spend(c->doc, plain ? area(box) / 2 : area(box) * vv_source_cost(source))) return;
    vv_blend_source(c, box, c->scratch->mask, source);
}

bool vv_box_covers(VvMatrix m, VividRect r, VvBounds box) {
    if (!(m.b == 0 && m.c == 0) && !(m.a == 0 && m.d == 0)) return false;
    r = vv_map_box(m, r);
    const float slack = 1.0f / 256;
    return r.x <= (float)box.left + slack && r.y <= (float)box.top + slack &&
           r.x + r.w >= (float)box.right - slack && r.y + r.h >= (float)box.bottom - slack;
}

void vv_layer_trim(VvSvg *c, VvLayer *l, VvMatrix m, VividRect r) {
    if (vv_box_covers(m, r, l->touched)) return;
    VvPoint p[4] = {{.x = r.x, .y = r.y, .move = true}, {.x = r.x + r.w, .y = r.y},
                    {.x = r.x + r.w, .y = r.y + r.h}, {.x = r.x, .y = r.y + r.h}};
    VvOutline o = {p, 4, 4};
    vv_outline_transform(&o, m);
    const VvBounds t = l->touched;
    if (area(t) <= 0) return;
    if (!cover(c, &o, false, t)) return;
    const uint8_t *mask = c->scratch->mask;
    for (int y = t.top; y < t.bottom; ++y) {
        uint32_t *to = vv_layer_at(l, t.left, y);
        for (int x = t.left; x < t.right; ++x, ++to, ++mask) *to = vv_scale_pixel(*to, *mask);
    }
}
