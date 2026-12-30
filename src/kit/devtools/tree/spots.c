#include "tree.h"

enum { TARGET = 24 };

struct VvBounds { float left, top, right, bottom; int low, high; };

bool vv_dev_small_target(VividRect r) { return r.w < TARGET - 0.01f || r.h < TARGET - 0.01f; }

static uint32_t woven(uint32_t x, uint32_t y) {
    uint32_t code = 0;
    for (unsigned bit = 0; bit < 16; ++bit)
        code |= (x >> bit & 1) << (2 * bit) | (y >> bit & 1) << (2 * bit + 1);
    return code;
}

static uint32_t share(float at, float from, float to) {
    return to > from ? (uint32_t)(vv_clamp((at - from) / (to - from), 0, 1) * 65535) : 0;
}

static int order(const void *a, const void *b) {
    const VvSpot *x = a, *y = b;
    if (x->layer != y->layer) return x->layer < y->layer ? -1 : 1;
    if (x->code != y->code) return x->code < y->code ? -1 : 1;
    return memcmp(&x->rect, &y->rect, sizeof(x->rect));
}

static struct VvBounds around(struct VvBounds a, struct VvBounds b) {
    return (struct VvBounds){vv_min(a.left, b.left), vv_min(a.top, b.top), vv_max(a.right, b.right),
        vv_max(a.bottom, b.bottom), a.low < b.low ? a.low : b.low, a.high > b.high ? a.high : b.high};
}

static struct VvBounds of(const VvSpot *s) {
    return (struct VvBounds){s->rect.x, s->rect.y, s->rect.x + s->rect.w,
        s->rect.y + s->rect.h, s->layer, s->layer};
}

bool vv_dev_spots_index(VvSpots *s) {
    if (!s->count) return true;
    struct VvBounds all = of(&s->items[0]);
    for (unsigned i = 1; i < s->count; ++i) all = around(all, of(&s->items[i]));
    for (unsigned i = 0; i < s->count; ++i) {
        VvSpot *at = &s->items[i];
        at->code = woven(share(at->rect.x + at->rect.w / 2, all.left, all.right),
            share(at->rect.y + at->rect.h / 2, all.top, all.bottom));
    }
    qsort(s->items, s->count, sizeof(*s->items), order);
    unsigned kept = 1;
    for (unsigned i = 1; i < s->count; ++i)
        if (order(&s->items[kept - 1], &s->items[i])) s->items[kept++] = s->items[i];
    s->count = kept;
    s->bounds = malloc(2 * (size_t)kept * sizeof(*s->bounds));
    if (!s->bounds) return false;
    for (unsigned i = 0; i < kept; ++i) s->bounds[kept + i] = of(&s->items[i]);
    for (unsigned i = kept; i-- > 1;) s->bounds[i] = around(s->bounds[2 * i], s->bounds[2 * i + 1]);
    return true;
}

void vv_dev_spots_free(VvSpots *s) {
    free(s->items);
    free(s->bounds);
    free(s->layers);
    *s = (VvSpots){0};
}

static bool close_to(VividRect r, VividRect o) {
    const float x = r.x + r.w / 2, y = r.y + r.h / 2, reach = TARGET / 2.0f - 0.01f;
    if (o.x <= r.x && o.y <= r.y && o.x + o.w >= r.x + r.w && o.y + o.h >= r.y + r.h) return false;
    const float dx = vv_max(vv_max(o.x - x, x - o.x - o.w), 0),
        dy = vv_max(vv_max(o.y - y, y - o.y - o.h), 0);
    if (dx * dx + dy * dy < reach * reach) return true;
    const float ox = o.x + o.w / 2 - x, oy = o.y + o.h / 2 - y;
    return vv_dev_small_target(o) && ox * ox + oy * oy < 4 * reach * reach;
}

bool vv_dev_spots_crowded(const VvSpots *s, uint32_t element, VividRect r) {
    if (!s->bounds) return false;
    const int layer = s->layers[element];
    const float x = r.x + r.w / 2, y = r.y + r.h / 2, reach = TARGET + 1;
    unsigned left[64] = {1}, count = 1;
    while (count) {
        const unsigned i = left[--count];
        const struct VvBounds *b = &s->bounds[i];
        if (layer < b->low || layer > b->high || b->left > x + reach || b->right < x - reach ||
                b->top > y + reach || b->bottom < y - reach) continue;
        if (i >= s->count) {
            if (s->items[i - s->count].layer == layer && close_to(r, s->items[i - s->count].rect))
                return true;
        }
        else { left[count++] = 2 * i; left[count++] = 2 * i + 1; }
    }
    return false;
}
