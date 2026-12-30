#include "filter.h"

static void saturate(float v, float m[20]) {
    const float r = 0.213f, g = 0.715f, b = 0.072f;
    const float out[] = {r + (1 - r) * v, g - g * v, b - b * v, 0, 0, r - r * v, g + (1 - g) * v, b - b * v,
        0, 0, r - r * v, g - g * v, b + (1 - b) * v, 0, 0, 0, 0, 0, 1, 0};
    memcpy(m, out, sizeof(out));
}

static void turn(float degrees, float m[20]) {
    const float a = degrees * 3.14159265f / 180, c = cosf(a), s = sinf(a);
    const float out[] = {
        0.213f + c * 0.787f - s * 0.213f, 0.715f - c * 0.715f - s * 0.715f, 0.072f - c * 0.072f + s * 0.928f,
            0, 0, 0.213f - c * 0.213f + s * 0.143f, 0.715f + c * 0.285f + s * 0.140f,
            0.072f - c * 0.072f - s * 0.283f, 0, 0, 0.213f - c * 0.213f - s * 0.787f,
            0.715f - c * 0.715f + s * 0.715f, 0.072f + c * 0.928f + s * 0.072f, 0, 0, 0, 0, 0, 1, 0};
    memcpy(m, out, sizeof(out));
}

static void toward(const float mix[9], float v, float m[20]) {
    for (unsigned i = 0; i < 3; ++i)
        for (unsigned k = 0; k < 3; ++k) m[i * 5 + k] = mix[i * 3 + k] * v + (i == k ? 1 - v : 0);
}

static void function(VvFunction kind, float v, float m[20]) {
    static const float gray[] = {0.2126f, 0.7152f, 0.0722f, 0.2126f, 0.7152f, 0.0722f,
        0.2126f, 0.7152f, 0.0722f};
    static const float sepia[] = {0.393f, 0.769f, 0.189f, 0.349f, 0.686f, 0.168f, 0.272f, 0.534f, 0.131f};
    const float part = vv_min(v, 1);
    float slope = 1, plus = 0;
    if (kind == VV_BRIGHTNESS) slope = v;
    if (kind == VV_CONTRAST) { slope = v; plus = 0.5f - v / 2; }
    if (kind == VV_INVERT) { slope = 1 - 2 * part; plus = part; }
    for (unsigned i = 0; i < 3; ++i) { m[i * 6] = slope; m[i * 5 + 4] = plus; }
    if (kind == VV_OPACITY) m[18] = part;
    if (kind == VV_GRAYSCALE) toward(gray, part, m);
    if (kind == VV_SEPIA) toward(sepia, part, m);
    if (kind == VV_SATURATE) saturate(v, m);
    if (kind == VV_HUE_ROTATE) turn(v, m);
}

static void read(const VvFilter *f, const VvStep *step, float m[20]) {
    float v[20];
    memset(m, 0, sizeof(v));
    m[0] = m[6] = m[12] = m[18] = 1;
    if (step->function) { function((VvFunction)step->function, step->v[0], m); return; }
    const VvSlice type = vv_svg_get(f->c->doc, step->node, VV_AT_TYPE);
    const unsigned n = vv_fe_numbers(f, step->node, VV_AT_VALUES, v, 20);
    if (vv_is(type, "saturate")) { if (n) saturate(vv_clamp(v[0], 0, 1), m); }
    else if (vv_is(type, "hueRotate")) { if (n) turn(v[0], m); }
    else if (vv_is(type, "luminanceToAlpha")) {
        memset(m, 0, sizeof(v));
        m[15] = 0.2125f; m[16] = 0.7154f; m[17] = 0.0721f;
    } else if (n == 20) memcpy(m, v, sizeof(v));
}

static uint32_t through(uint32_t p, const float m[20]) {
    const uint32_t alpha = p >> 24;
    const float a = (float)alpha / 255, by = alpha ? 1 / (float)alpha : 0;
    const float r = (float)(p & 255) * by, g = (float)(p >> 8 & 255) * by, b = (float)(p >> 16 & 255) * by;
    float v[4];
    for (unsigned i = 0; i < 4; ++i, m += 5)
        v[i] = vv_clamp(r * m[0] + g * m[1] + b * m[2] + a * m[3] + m[4], 0, 1);
    const float scale = v[3] * 255;
    const uint8_t out[4] = {(uint8_t)(v[0] * scale + 0.5f), (uint8_t)(v[1] * scale + 0.5f),
        (uint8_t)(v[2] * scale + 0.5f), (uint8_t)(scale + 0.5f)};
    return vv_pack_pixel(out);
}

bool vv_fe_matrix(VvFilter *f, const VvStep *step, VvStage *s) {
    float m[20];
    read(f, step, m);
    vv_tinge(f, m[3] > 0 || m[4] > 0 || m[8] > 0 || m[9] > 0 || m[13] > 0 || m[14] > 0);
    const uint32_t clear = through(0, m);
    const VvBounds t = clear ? s->layer.box : s->layer.touched;
    if (!vv_stage_spend(f, t, 6)) return false;
    for (int y = t.top; y < t.bottom; ++y) {
        uint32_t *row = vv_layer_at(&s->layer, t.left, y), last = 0, now = clear;
        for (int i = 0; i < vv_wide(t); ++i) {
            if (row[i] != last) { last = row[i]; now = through(last, m); }
            row[i] = now;
        }
    }
    s->layer.touched = t;
    return true;
}

bool vv_fe_flood(VvFilter *f, const VvGlow *glow, VvStage *s) {
    const uint32_t color = vv_glow_pixel(f, glow, false);
    const VvBounds t = s->layer.box;
    s->linear = false;
    if (!color) { vv_stage_crop(f, &s->layer, (VvBounds){0}); return true; }
    if (!vv_stage_spend(f, t, 1)) return false;
    for (size_t i = 0, n = (size_t)vv_wide(t) * (size_t)vv_high(t); i < n; ++i) s->layer.pixels[i] = color;
    s->layer.touched = t;
    return true;
}

bool vv_fe_tint(VvFilter *f, const VvGlow *glow, VvStage *s) {
    const VvBounds t = s->layer.touched;
    const uint32_t color = vv_glow_pixel(f, glow, s->linear);
    if (!vv_stage_spend(f, t, 1)) return false;
    for (int y = t.top; y < t.bottom; ++y) {
        uint32_t *row = vv_layer_at(&s->layer, t.left, y);
        for (int i = 0; i < vv_wide(t); ++i) row[i] = vv_scale_pixel(color, row[i] >> 24);
    }
    return true;
}
