#include "filter.h"

static void fill(const VvFilter *f, unsigned node, uint8_t table[256]) {
    enum { MOST = 256 };
    float v[MOST];
    const VvSlice type = vv_svg_get(f->c->doc, node, VV_AT_TYPE);
    const bool steps = vv_is(type, "discrete"), line = vv_is(type, "linear"), curve = vv_is(type, "gamma");
    const unsigned n = steps || vv_is(type, "table") ? vv_fe_numbers(f, node, VV_AT_TABLE, v, MOST) : 0;
    if (!n && !line && !curve) {
        const bool same = steps || vv_is(type, "table") || vv_is(type, "identity");
        for (unsigned i = 0; i < 256 && same; ++i) table[i] = (uint8_t)i;
        return;
    }
#define GET(name, otherwise) vv_fe_number(f, node, name, otherwise)
    const float slope = GET(VV_AT_SLOPE, 1), plus = line ? GET(VV_AT_INTERCEPT, 0) : GET(VV_AT_OFFSET, 0);
    const float high = GET(VV_AT_AMPLITUDE, 1), power = GET(VV_AT_EXPONENT, 1);
#undef GET
    for (unsigned i = 0; i < 256; ++i) {
        const float c = (float)i / 255;
        float out;
        if (line) out = slope * c + plus;
        else if (curve) out = high * powf(c, power) + plus;
        else if (steps) out = v[i * n / 255 < n ? i * n / 255 : n - 1];
        else {
            const unsigned k = i * (n - 1) / 255, next = k + 1 < n ? k + 1 : k;
            out = v[k] + (c * (float)(n - 1) - (float)k) * (v[next] - v[k]);
        }
        table[i] = (uint8_t)(vv_clamp(out, 0, 1) * 255 + 0.5f);
    }
}

static uint32_t through(uint32_t p, uint8_t (*table)[256]) {
    const uint32_t a = p >> 24, alpha = table[3][a];
    uint32_t out = alpha << 24;
    for (unsigned i = 0; i < 3; ++i) {
        const uint32_t v = a ? ((p >> i * 8 & 255) * 255 + a / 2) / a : 0;
        out |= (table[i][v < 255 ? v : 255] * alpha + 127) / 255 << i * 8;
    }
    return out;
}

bool vv_fe_transfer(VvFilter *f, const VvStep *step, VvStage *s) {
    const VvSvgDoc *doc = f->c->doc;
    uint8_t table[4][256];
    for (unsigned i = 0; i < 1024; ++i) table[i / 256][i % 256] = (uint8_t)i;
    for (unsigned i = doc->nodes[step->node].first; i && vv_spend(doc, 50); i = doc->nodes[i].next) {
        const uint8_t tag = doc->nodes[i].tag;
        if (tag < VV_FE_FUNC_A || tag > VV_FE_FUNC_R || !vv_spend(doc, 5000)) continue;
        fill(f, i, table[tag == VV_FE_FUNC_A ? 3 : tag == VV_FE_FUNC_R ? 0 : tag == VV_FE_FUNC_G ? 1 : 2]);
    }
    vv_tinge(f, table[0][0] || table[1][0] || table[2][0]);
    const VvBounds t = table[3][0] ? s->layer.box : s->layer.touched;
    if (!vv_stage_spend(f, t, 4)) return false;
    for (int y = t.top; y < t.bottom; ++y) {
        uint32_t *row = vv_layer_at(&s->layer, t.left, y), last = 0, now = through(0, table);
        for (int i = 0; i < vv_wide(t); ++i) {
            if (row[i] != last) { last = row[i]; now = through(last, table); }
            row[i] = now;
        }
    }
    s->layer.touched = t;
    return true;
}
