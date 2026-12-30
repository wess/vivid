#include "filter.h"

enum { LANES = 64 };

static inline void best(uint8_t *restrict to, const uint8_t *restrict a, const uint8_t *restrict b,
                        bool grow, unsigned lanes) {
    if (grow) for (unsigned i = 0; i < lanes; ++i) to[i] = a[i] > b[i] ? a[i] : b[i];
    else for (unsigned i = 0; i < lanes; ++i) to[i] = a[i] < b[i] ? a[i] : b[i];
}

static inline void slide(uint8_t *line, uint8_t *start, uint8_t *end, unsigned n, unsigned back,
                         unsigned size, bool grow, const unsigned lanes) {
    for (unsigned k = 0; k < n; ++k) {
        uint8_t *to = start + (size_t)k * lanes;
        if (k % size == 0) memcpy(to, line + (size_t)k * lanes, lanes);
        else best(to, line + (size_t)k * lanes, to - lanes, grow, lanes);
    }
    for (unsigned k = n; k-- > 0;) {
        uint8_t *to = end + (size_t)k * lanes;
        if (k == n - 1 || k % size == size - 1) memcpy(to, line + (size_t)k * lanes, lanes);
        else best(to, line + (size_t)k * lanes, to + lanes, grow, lanes);
    }
    for (unsigned k = 0; k < n; ++k) {
        uint8_t *to = line + (size_t)k * lanes;
        const unsigned a = k > back ? k - back : 0, z = k + size - back < n ? k + size - back - 1 : n - 1;
        const uint8_t *head = start + (size_t)z * lanes, *tail = end + (size_t)a * lanes;
        if (a / size == z / size) memcpy(to, a % size ? tail : head, lanes);
        else best(to, head, tail, grow, lanes);
    }
}

static uint8_t *room(VvFilter *f, unsigned n, size_t *bytes) {
    *bytes = (size_t)n * LANES * 3;
    if (*bytes > *f->c->doc->memory || !vv_spend(f->c->doc, (int64_t)(*bytes / 16))) return NULL;
    uint8_t *out = malloc(*bytes);
    if (out) *f->c->doc->memory -= *bytes;
    return out;
}

static bool sweep(VvFilter *f, VvLayer *l, VvBounds w, unsigned back, unsigned size,
                  bool grow, bool upright) {
    enum { SIDE = LANES / 4 };
    const unsigned n = (unsigned)(upright ? vv_high(w) : vv_wide(w)),
        rows = (unsigned)(upright ? vv_wide(w) : vv_high(w));
    size_t bytes;
    uint8_t *line = vv_stage_spend(f, w, upright ? 2 : 8) ? room(f, n, &bytes) : NULL;
    if (!line) return false;
    uint8_t *const start = line + (size_t)n * LANES, *const end = start + (size_t)n * LANES;
    for (unsigned i = 0; i < rows; i += upright ? SIDE : 1) {
        if (!upright) {
            uint32_t *row = vv_layer_at(l, w.left, w.top + (int)i);
            memcpy(line, row, (size_t)n * 4);
            slide(line, start, end, n, back, size, grow, 4);
            memcpy(row, line, (size_t)n * 4);
            continue;
        }
        const size_t wide = (rows - i < SIDE ? rows - i : SIDE) * 4;
        for (unsigned y = 0; y < n; ++y)
            memcpy(line + (size_t)y * LANES, vv_layer_at(l, w.left + (int)i, w.top + (int)y), wide);
        slide(line, start, end, n, back, size, grow, LANES);
        for (unsigned y = 0; y < n; ++y)
            memcpy(vv_layer_at(l, w.left + (int)i, w.top + (int)y), line + (size_t)y * LANES, wide);
    }
    *f->c->doc->memory += bytes;
    free(line);
    return true;
}

bool vv_fe_morph(VvFilter *f, VvStage *s, float x, float y, bool grow) {
    if (!(x > 0) || !(y > 0)) { vv_stage_crop(f, &s->layer, (VvBounds){0}); return true; }
    const VvBounds reach = s->layer.box, t = s->layer.touched;
    if (vv_wide(t) <= 0) return true;
    const int across = (int)ceilf(vv_min(x, 1e5f)), down = (int)ceilf(vv_min(y, 1e5f));
    VvBounds w = {t.left - across, t.top - down, t.right + across, t.bottom + down};
    w = vv_bounds_overlap(w, reach);
    if (!sweep(f, &s->layer, w, (unsigned)across, (unsigned)across * 2, grow, false) ||
        !sweep(f, &s->layer, w, (unsigned)down, (unsigned)down * 2, grow, true)) return false;
    s->layer.touched = w;
    return true;
}
