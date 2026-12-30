#include "svg.h"

static uint32_t mix(uint32_t p, uint32_t q, uint32_t f) {
    const uint32_t g = 256 - f;
    const uint32_t a = ((p & 0xff00ff) * g + (q & 0xff00ff) * f + 0x800080) >> 8 & 0xff00ff;
    const uint32_t b = ((p >> 8 & 0xff00ff) * g + (q >> 8 & 0xff00ff) * f + 0x800080) & 0xff00ff00;
    return a | b;
}

static unsigned index_of(int i, unsigned n, bool repeat) {
    if (i >= 0 && i < (int)n) return (unsigned)i;
    if (!repeat) return i < 0 ? 0 : n - 1;
    i %= (int)n;
    return (unsigned)(i < 0 ? i + (int)n : i);
}

static uint32_t fetch(const VvSource *s, int x, int y) {
    const bool repeat = s->spread == VV_SPREAD_REPEAT;
    return s->pixels[(size_t)index_of(y, s->height, repeat) * s->width + index_of(x, s->width, repeat)];
}

static float inner(float t) { return (1 + t * (9 + t * (27 - 21 * t))) / 18; }
static float outer(float t) { return t * t * (7 * t - 6) / 18; }

static uint32_t cubic(const VvSource *s, int x, int y, float fx, float fy) {
    const float across[4] = {outer(1 - fx), inner(1 - fx), inner(fx), outer(fx)};
    const float down[4] = {outer(1 - fy), inner(1 - fy), inner(fy), outer(fy)};
    const bool repeat = s->spread == VV_SPREAD_REPEAT;
    unsigned column[4];
    float sum[4] = {0};
    for (int i = 0; i < 4; ++i) column[i] = index_of(x + i - 1, s->width, repeat);
    for (int j = 0; j < 4; ++j) {
        const uint32_t *row = s->pixels + (size_t)index_of(y + j - 1, s->height, repeat) * s->width;
        const uint8_t *a = (const uint8_t *)&row[column[0]], *b = (const uint8_t *)&row[column[1]];
        const uint8_t *c = (const uint8_t *)&row[column[2]], *d = (const uint8_t *)&row[column[3]];
        for (unsigned n = 0; n < 4; ++n)
            sum[n] += ((float)a[n] * across[0] + (float)b[n] * across[1] + (float)c[n] * across[2] +
                (float)d[n] * across[3]) * down[j];
    }
    uint8_t out[4];
    out[3] = (uint8_t)(vv_clamp(sum[3], 0, 255) + 0.5f);
    for (unsigned n = 0; n < 3; ++n) out[n] = (uint8_t)(vv_clamp(sum[n], 0, out[3]) + 0.5f);
    return vv_pack_pixel(out);
}

void vv_pixels_row(const VvSource *s, int x, int y, unsigned count, uint32_t *out) {
    const VvMatrix m = s->from;
    const float px = (float)x + 0.5f, py = (float)y + 0.5f, w = (float)s->width, h = (float)s->height;
    const float half = s->filter == VV_NEAREST_FILTER ? 0 : 0.5f;
    for (unsigned i = 0; i < count; ++i) {
        const float at = px + (float)i;
        float u = m.a * at + m.c * py + m.e, v = m.b * at + m.d * py + m.f;
        if (s->spread == VV_SPREAD_REPEAT) { u -= vv_floor(u / w) * w; v -= vv_floor(v / h) * h; }
        u = vv_clamp(u, -2, w + 2) - half;
        v = vv_clamp(v, -2, h + 2) - half;
        const float left = vv_floor(u), top = vv_floor(v);
        const int ix = (int)left, iy = (int)top;
        uint32_t p;
        if (s->filter == VV_NEAREST_FILTER) p = fetch(s, ix, iy);
        else if (s->filter == VV_CUBIC_FILTER) p = cubic(s, ix, iy, u - left, v - top);
        else {
            const uint32_t fx = (uint32_t)((u - left) * 256 + 0.5f), fy = (uint32_t)((v - top) * 256 + 0.5f);
            p = fx ? mix(fetch(s, ix, iy), fetch(s, ix + 1, iy), fx) : fetch(s, ix, iy);
            if (fy)
                p = mix(p, fx ? mix(fetch(s, ix, iy + 1), fetch(s, ix + 1, iy + 1), fx) :
                    fetch(s, ix, iy + 1), fy);
        }
        out[i] = vv_scale_pixel(p, s->alpha);
    }
}

static uint32_t *halved(const uint32_t *from, unsigned w, unsigned h, unsigned nw, unsigned nh) {
    uint32_t *to = malloc((size_t)nw * nh * 4), *out = to;
    const unsigned dx = nw < w ? 2 : 1, dy = nh < h ? 2 : 1;
    for (unsigned y = 0; to && y < nh; ++y) for (unsigned x = 0; x < nw; ++x) {
        const uint32_t *row = from + (size_t)y * dy * w,
            *next = y * dy + dy - 1 < h ? row + (size_t)(dy - 1) * w : row;
        const unsigned left = x * dx, right = left + dx - 1 < w ? left + dx - 1 : w - 1;
        const uint32_t p[4] = {row[left], row[right], next[left], next[right]};
        uint32_t even = 0x20002, odd = 0x20002;
        for (unsigned i = 0; i < 4; ++i) { even += p[i] & 0xff00ff; odd += p[i] >> 8 & 0xff00ff; }
        *out++ = (even >> 2 & 0xff00ff) | (odd >> 2 & 0xff00ff) << 8;
    }
    return to;
}

void vv_pixels_shrink(VvSvg *c, VvSource *s) {
    for (;;) {
        const float across = hypotf(s->from.a, s->from.c), down = hypotf(s->from.b, s->from.d);
        const unsigned w = across > 1.5f && s->width > 1 ? (s->width + 1) / 2 : s->width;
        const unsigned h = down > 1.5f && s->height > 1 ? (s->height + 1) / 2 : s->height;
        if ((w == s->width && h == s->height) || !vv_spend(c->doc, (int64_t)s->width * s->height * 2)) return;
        uint32_t *pixels = halved(s->pixels, s->width, s->height, w, h);
        if (!pixels) return;
        const float kx = w == s->width ? 1 : 0.5f, ky = h == s->height ? 1 : 0.5f;
        s->from = vv_matrix((VvMatrix){kx, 0, 0, ky, 0, 0}, s->from);
        free(s->own);
        s->pixels = s->own = pixels;
        s->width = w;
        s->height = h;
    }
}
