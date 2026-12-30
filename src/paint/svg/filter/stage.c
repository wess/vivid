#include "filter.h"

bool vv_stage_spend(VvFilter *f, VvBounds b, int64_t cost) {
    const int64_t area = b.right > b.left && b.bottom > b.top ? (int64_t)vv_wide(b) * vv_high(b) : 0;
    return vv_spend(f->c->doc, 200 + area * cost);
}

void vv_tinge(VvFilter *f, bool colored) { if (colored && !f->c->masking) f->c->colored = true; }

VvBounds vv_bounds_grow(VvBounds b, float x, float y) {
    const int w = (int)ceilf(vv_clamp(x, 0, 1e6f)), h = (int)ceilf(vv_clamp(y, 0, 1e6f));
    return (VvBounds){b.left - w, b.top - h, b.right + w, b.bottom + h};
}

VvBounds vv_bounds_shift(VvBounds b, int x, int y) {
    return (VvBounds){b.left + x, b.top + y, b.right + x, b.bottom + y};
}

bool vv_stage_open(VvFilter *f, VvStage *out) {
    VvSvg free = *f->c;
    free.to = NULL;
    *out = (VvStage){0};
    return vv_layer_open(&free, f->reach, &out->layer);
}

void vv_stage_close(VvFilter *f, VvStage *s) {
    if (s->layer.pixels) vv_layer_close(f->c, &s->layer);
    s->layer = (VvLayer){0};
}

bool vv_stage_copy(VvFilter *f, const VvStage *from, VvStage *out) {
    if (!vv_stage_open(f, out)) return false;
    const VvBounds t = vv_bounds_overlap(from->layer.touched, out->layer.box);
    if (!vv_stage_spend(f, t, 1)) return false;
    out->linear = from->linear;
    for (int y = t.top; y < t.bottom; ++y)
        memcpy(vv_layer_at(&out->layer, t.left, y), vv_layer_at(&from->layer, t.left, y),
            (size_t)vv_wide(t) * 4);
    out->layer.touched = t;
    return true;
}

void vv_stage_crop(VvFilter *f, VvLayer *l, VvBounds to) {
    const VvBounds t = l->touched, k = vv_bounds_overlap(t, to);
    if (t.left == k.left && t.top == k.top && t.right == k.right && t.bottom == k.bottom) return;
    vv_stage_spend(f, t, 1);
    for (int y = t.top; y < t.bottom; ++y) {
        uint32_t *row = vv_layer_at(l, t.left, y);
        if (y < k.top || y >= k.bottom) { memset(row, 0, (size_t)vv_wide(t) * 4); continue; }
        memset(row, 0, (size_t)(k.left - t.left) * 4);
        memset(row + (k.right - t.left), 0, (size_t)(t.right - k.right) * 4);
    }
    l->touched = k;
}

static float brighter(float v) { return v <= 0.0031308f ? v * 12.92f : 1.055f * powf(v, 1 / 2.4f) - 0.055f; }

static const uint8_t *shades(VvSvgDoc *doc) {
    if (doc->shades || !vv_spend(doc, 20000) || !(doc->shades = malloc(512))) return doc->shades;
    for (unsigned i = 0; i < 256; ++i) {
        doc->shades[i] = (uint8_t)(vv_linear((float)i / 255) * 255 + 0.5f);
        doc->shades[256 + i] = (uint8_t)(vv_clamp(brighter((float)i / 255), 0, 1) * 255 + 0.5f);
    }
    return doc->shades;
}

/* The table is for colors without alpha, so alpha comes out first and goes back in after. */
static uint32_t through(uint32_t p, const uint8_t *table) {
    const uint32_t a = p >> 24;
    uint32_t c[3] = {p & 255, p >> 8 & 255, p >> 16 & 255};
    if (!a) return 0;
    for (unsigned i = 0; i < 3; ++i) {
        const uint32_t v = a == 255 ? c[i] : (c[i] * 255 + a / 2) / a;
        c[i] = (table[v < 255 ? v : 255] * a + 127) / 255;
    }
    return c[0] | c[1] << 8 | c[2] << 16 | a << 24;
}

bool vv_stage_space(VvFilter *f, VvStage *s, bool linear) {
    if (s->linear == linear) return true;
    const VvBounds t = s->layer.touched;
    const uint8_t *table = shades(f->c->doc);
    if (!table || !vv_stage_spend(f, t, 4)) return false;
    if (!linear) table += 256;
    for (int y = t.top; y < t.bottom; ++y) {
        uint32_t *row = vv_layer_at(&s->layer, t.left, y), last = 0, now = 0;
        for (int i = 0; i < vv_wide(t); ++i) {
            if (!(row[i] & 0xffffff)) continue;
            if (row[i] != last) { last = row[i]; now = through(last, table); }
            row[i] = now;
        }
    }
    s->linear = linear;
    return true;
}

uint32_t vv_glow_pixel(VvFilter *f, const VvGlow *glow, bool linear) {
    const float a = vv_clamp(glow->alpha, 0, 1), from[3] = {glow->color.r, glow->color.g, glow->color.b};
    uint8_t c[4] = {0, 0, 0, (uint8_t)(a * 255 + 0.5f)};
    vv_tinge(f, glow->own);
    for (unsigned i = 0; i < 3; ++i) {
        const float v = vv_clamp(from[i], 0, 1);
        c[i] = (uint8_t)((linear ? vv_linear(v) : v) * a * 255 + 0.5f);
    }
    return vv_pack_pixel(c);
}
