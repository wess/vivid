#if defined(__linux__)
#include "picture.h"

static uint8_t channel(unsigned long pixel, unsigned long mask) {
    if (!mask) return 0;
    while (!(mask & 1)) { mask >>= 1; pixel >>= 1; }
    return (uint8_t)(((pixel & mask) * 255 + mask / 2) / mask);
}

void x11_picture_read(X11Picture *to, XImage *image, const Visual *v) {
    const bool plain = image->bits_per_pixel == 32 && image->byte_order == LSBFirst &&
        v->red_mask == 0xff0000 && v->green_mask == 0xff00 && v->blue_mask == 0xff;
    for (unsigned y = 0; y < to->h; ++y) {
        uint8_t *out = to->pixels + (size_t)y * to->w * 4;
        if (plain) {
            memcpy(out, image->data + (size_t)y * (size_t)image->bytes_per_line, (size_t)to->w * 4);
            continue;
        }
        for (unsigned x = 0; x < to->w; ++x, out += 4) {
            const unsigned long pixel = XGetPixel(image, (int)x, (int)y);
            out[0] = channel(pixel, v->blue_mask);
            out[1] = channel(pixel, v->green_mask);
            out[2] = channel(pixel, v->red_mask);
            out[3] = 255;
        }
    }
}

void x11_picture_pointer(X11Picture *to, const unsigned long *pixels, unsigned w, unsigned h, int x, int y) {
    for (unsigned row = 0; row < h; ++row) {
        const int at = y + (int)row;
        if (at < 0 || at >= (int)to->h) continue;
        for (unsigned column = 0; column < w; ++column) {
            const int across = x + (int)column;
            const unsigned long p = pixels[(size_t)row * w + column];
            const unsigned rest = 255 - (unsigned)(p >> 24 & 255);
            if (across < 0 || across >= (int)to->w || rest == 255) continue;
            uint8_t *out = to->pixels + ((size_t)at * to->w + (size_t)across) * 4;
            for (unsigned i = 0; i < 3; ++i) {
                const unsigned sum = (unsigned)(p >> (8 * i) & 255) + (out[i] * rest + 127) / 255;
                out[i] = (uint8_t)(sum > 255 ? 255 : sum);
            }
        }
    }
}

void x11_picture_shrink(X11Picture *to, const X11Picture *from) {
    for (unsigned y = 0; y < to->h; ++y) {
        const unsigned top = (unsigned)((uint64_t)y * from->h / to->h),
            low = (unsigned)((uint64_t)(y + 1) * from->h / to->h);
        for (unsigned x = 0; x < to->w; ++x) {
            const unsigned left = (unsigned)((uint64_t)x * from->w / to->w),
                right = (unsigned)((uint64_t)(x + 1) * from->w / to->w);
            uint64_t sum[3] = {0};
            for (unsigned j = top; j < low; ++j) {
                const uint8_t *in = from->pixels + ((size_t)j * from->w + left) * 4;
                for (unsigned i = left; i < right; ++i, in += 4)
                    for (unsigned c = 0; c < 3; ++c) sum[c] += in[c];
            }
            const uint64_t count = (uint64_t)(low - top) * (right - left);
            uint8_t *out = to->pixels + ((size_t)y * to->w + x) * 4;
            for (unsigned c = 0; c < 3; ++c) out[c] = (uint8_t)((sum[c] + count / 2) / count);
            out[3] = 255;
        }
    }
}
#else
typedef int vivid_x11_picture_unused;
#endif
