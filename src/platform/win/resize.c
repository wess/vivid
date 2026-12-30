#if defined(_WIN32)
#include "film.h"

typedef struct { int64_t x, y, right_x, right_y, down_x, down_y; } Path;

static Path path(unsigned sw, unsigned sh, DXGI_MODE_ROTATION turn, unsigned w, unsigned h) {
    const bool side = turn == DXGI_MODE_ROTATION_ROTATE90 || turn == DXGI_MODE_ROTATION_ROTATE270;
    const int64_t one = 65536, across = (int64_t)(side ? sh : sw) * one / w,
        down = (int64_t)(side ? sw : sh) * one / h;
    const int64_t x = across / 2 - one / 2, y = down / 2 - one / 2;
    const int64_t far_x = ((int64_t)sw - 1) * one, far_y = ((int64_t)sh - 1) * one;
    switch (turn) {
        case DXGI_MODE_ROTATION_ROTATE90: return (Path){y, far_y - x, 0, -across, down, 0};
        case DXGI_MODE_ROTATION_ROTATE180: return (Path){far_x - x, far_y - y, -across, 0, 0, -down};
        case DXGI_MODE_ROTATION_ROTATE270: return (Path){far_x - y, x, 0, across, -down, 0};
        default: return (Path){x, y, across, 0, 0, down};
    }
}

static int64_t within(int64_t v, int64_t high) { return v < 0 ? 0 : v > high ? high : v; }

static uint32_t load(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }

static uint32_t mix(uint32_t a, uint32_t b, uint32_t part) {
    const uint32_t mask = 0x00ff00ff;
    const uint32_t even = ((a & mask) * (256 - part) + (b & mask) * part) >> 8 & mask;
    const uint32_t odd = ((a >> 8 & mask) * (256 - part) + (b >> 8 & mask) * part) & ~mask;
    return even | odd;
}

void win_resize(const uint8_t *from, size_t stride, unsigned sw, unsigned sh, DXGI_MODE_ROTATION turn,
                uint8_t *to, unsigned w, unsigned h) {
    const Path p = path(sw, sh, turn, w, h);
    if (p.right_x == 65536 && p.down_y == 65536) {
        for (unsigned y = 0; y < h; ++y) memcpy(to + (size_t)y * w * 4, from + y * stride, (size_t)w * 4);
        return;
    }
    const int64_t far_x = ((int64_t)sw - 1) * 65536, far_y = ((int64_t)sh - 1) * 65536;
    for (unsigned row = 0; row < h; ++row)
        for (unsigned column = 0; column < w; ++column) {
            const int64_t x = within(p.x + p.right_x * column + p.down_x * row, far_x);
            const int64_t y = within(p.y + p.right_y * column + p.down_y * row, far_y);
            const uint8_t *at = from + (size_t)(y >> 16) * stride + (size_t)(x >> 16) * 4;
            const size_t right = x < far_x ? 4 : 0, below = y < far_y ? stride : 0;
            const uint32_t fx = (uint32_t)(x & 0xffff) >> 8, fy = (uint32_t)(y & 0xffff) >> 8;
            const uint32_t out = mix(mix(load(at), load(at + right), fx),
                mix(load(at + below), load(at + below + right), fx), fy);
            memcpy(to + ((size_t)row * w + column) * 4, &out, 4);
        }
}
#else
typedef int vivid_resize_unused;
#endif
