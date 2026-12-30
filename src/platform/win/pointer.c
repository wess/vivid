#if defined(_WIN32)
#include "film.h"

static WinDot plain(uint8_t b, uint8_t g, uint8_t r, uint8_t a) {
    return (WinDot){{(uint8_t)(b * a / 255), (uint8_t)(g * a / 255), (uint8_t)(r * a / 255)}, a, {0, 0, 0}};
}

static WinDot mono(const uint8_t *keep, const uint8_t *turn, unsigned x) {
    const bool k = keep[x / 8] >> (7 - x % 8) & 1, t = turn[x / 8] >> (7 - x % 8) & 1;
    const uint8_t on = t ? 255 : 0;
    return k ? (WinDot){{0, 0, 0}, 0, {on, on, on}} : plain(on, on, on, 255);
}

bool win_pointer_shape(WinPointer *p, const uint8_t *bytes, size_t n,
                       const DXGI_OUTDUPL_POINTER_SHAPE_INFO *s) {
    const bool one_bit = s->Type == DXGI_OUTDUPL_POINTER_SHAPE_TYPE_MONOCHROME;
    const bool masked = s->Type == DXGI_OUTDUPL_POINTER_SHAPE_TYPE_MASKED_COLOR;
    const unsigned w = s->Width, h = one_bit ? s->Height / 2 : s->Height;
    p->width = p->height = 0;
    if (!w || !h || w > 1024 || h > 1024 || (one_bit ? (w + 7) / 8 : w * 4) > s->Pitch ||
            (size_t)s->Pitch * s->Height > n || !vv_reserve((void **)&p->dots, &p->capacity, (size_t)w * h,
            sizeof(*p->dots), 1u << 21)) return false;
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x) {
            const uint8_t *row = bytes + (size_t)y * s->Pitch, *c = row + (size_t)x * 4;
            p->dots[(size_t)y * w + x] = one_bit ? mono(row, row + (size_t)h * s->Pitch, x) : masked &&
                c[3] ? (WinDot){{0, 0, 0}, 0, {c[0], c[1], c[2]}} : plain(c[0], c[1],
                c[2], masked ? 255 : c[3]);
        }
    p->width = w;
    p->height = h;
    return true;
}

static void blend(const WinPointer *p, int left, int top, int right, int bottom, uint8_t *to) {
    unsigned color[3] = {0}, flip[3] = {0}, cover = 0;
    const unsigned all = (unsigned)((right - left) * (bottom - top));
    for (int y = top < 0 ? 0 : top; y < bottom && y < (int)p->height; ++y)
        for (int x = left < 0 ? 0 : left; x < right && x < (int)p->width; ++x) {
            const WinDot *d = &p->dots[(size_t)y * p->width + (size_t)x];
            cover += d->cover;
            for (unsigned c = 0; c < 3; ++c) { color[c] += d->color[c]; flip[c] += d->flip[c]; }
        }
    for (unsigned c = 0; c < 3; ++c) {
        const int seen = (int)((to[c] * (255 - cover / all) + 127) / 255 + color[c] / all);
        const int out = seen + (255 - 2 * seen) * (int)(flip[c] / all) / 255;
        to[c] = (uint8_t)(out < 0 ? 0 : out > 255 ? 255 : out);
    }
}

void win_pointer_draw(const WinPointer *p, uint8_t *bgra, unsigned w, unsigned h,
                      unsigned whole_w, unsigned whole_h) {
    if (!p->visible || !p->width || !w || !h || p->x > 1 << 20 || p->x < -(1 << 20) ||
            p->y > 1 << 20 || p->y < -(1 << 20)) return;
    const int64_t right = (int64_t)p->x + p->width, bottom = (int64_t)p->y + p->height;
    const int64_t x0 = p->x > 0 ? (int64_t)p->x * w / whole_w : 0,
        y0 = p->y > 0 ? (int64_t)p->y * h / whole_h : 0;
    for (int64_t y = y0; y < h && y * whole_h < bottom * h; ++y)
        for (int64_t x = x0; x < w && x * whole_w < right * w; ++x) {
            const int l = (int)(x * whole_w / w), t = (int)(y * whole_h / h);
            const int r = (int)((x + 1) * whole_w / w), b = (int)((y + 1) * whole_h / h);
            blend(p, l - p->x, t - p->y, (r > l ? r : l + 1) - p->x, (b > t ? b : t + 1) - p->y,
                bgra + ((size_t)y * w + (size_t)x) * 4);
        }
}
#else
typedef int vivid_pointer_unused;
#endif
