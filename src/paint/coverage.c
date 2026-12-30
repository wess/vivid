#include "path.h"

enum { SAMPLES = 8, ONE = 256, BLOCK = 16 };

typedef struct { int *row; uint8_t *hot; bool crisp; } Line;

typedef struct { float x0, y0, slope; int wind; unsigned first, last, next; } Edge;
typedef struct { float x; unsigned edge; } Crossing;

static bool above(Crossing a, Crossing b) { return a.x > b.x; }

static void sift(Crossing *c, unsigned at, unsigned n) {
    for (unsigned child; (child = at * 2 + 1) < n; at = child) {
        if (child + 1 < n && above(c[child + 1], c[child])) child++;
        if (!above(c[child], c[at])) return;
        const Crossing t = c[at];
        c[at] = c[child];
        c[child] = t;
    }
}

static unsigned sort(Crossing *c, unsigned n) {
    const unsigned most = n * 8 + 64;
    unsigned moves = most;
    for (unsigned i = 1; i < n; ++i) {
        const Crossing one = c[i];
        unsigned k = i;
        for (; k && above(c[k - 1], one) && moves; --k, --moves) c[k] = c[k - 1];
        c[k] = one;
        if (moves) continue;
        for (unsigned j = n / 2; j--;) sift(c, j, n);
        for (unsigned j = n; --j;) {
            const Crossing t = c[0];
            c[0] = c[j];
            c[j] = t;
            sift(c, 0, j);
        }
        return n * 40;
    }
    return most - moves;
}

static void change(Line line, float x, int sign) {
    if (line.crisp) x = floorf(x + 0.5f);
    const int at = (int)(x * (float)ONE), pixel = at / ONE, part = at % ONE;
    line.row[pixel] += sign * (ONE - part);
    line.row[pixel + 1] += sign * part;
    line.hot[pixel / BLOCK] = line.hot[(pixel + 1) / BLOCK] = 1;
}

static void span(Line line, const Crossing *c, const Edge *edges, unsigned n, bool even_odd, float w) {
    int wind = 0;
    bool in = false;
    for (unsigned i = 0; i < n; ++i) {
        wind += edges[c[i].edge].wind;
        const bool now = even_odd ? wind & 1 : wind != 0;
        if (now == in) continue;
        change(line, vv_clamp(c[i].x, 0, w), now ? 1 : -1);
        in = now;
    }
    if (in) change(line, w, -1);
}

static uint8_t shade(int sum) { return (uint8_t)((sum * 255 + SAMPLES * ONE / 2) / (SAMPLES * ONE)); }

static void settle(Line line, unsigned w, uint8_t *to) {
    int sum = 0;
    for (unsigned x = 0; x < w; x += BLOCK) {
        const unsigned n = w - x < BLOCK ? w - x : BLOCK;
        if (!line.hot[x / BLOCK]) { memset(to + x, shade(sum), n); continue; }
        line.hot[x / BLOCK] = 0;
        for (unsigned i = x; i < x + n; ++i) {
            sum += line.row[i];
            line.row[i] = 0;
            to[i] = shade(sum);
        }
    }
    line.row[w] = line.row[w + 1] = 0;
    line.hot[w / BLOCK] = line.hot[(w + 1) / BLOCK] = 0;
}

static unsigned sample(float y, unsigned rows, bool crisp) {
    const float at = crisp ? floorf(y + 0.5f) * (float)SAMPLES : ceilf(y * (float)SAMPLES - 0.5f);
    return (unsigned)vv_clamp(at, 0, (float)rows);
}

static unsigned collect(const VvOutline *o, bool crisp, float dx, float dy, unsigned rows, Edge *edges,
                        unsigned *starts, int64_t *cost) {
    unsigned count = 0, start = 0;
    for (unsigned i = 0; i < o->count; ++i) {
        if (o->points[i].move) start = i;
        const bool ends = i + 1 == o->count || o->points[i + 1].move;
        VvPoint a = o->points[i], b = o->points[ends ? start : i + 1];
        const int wind = a.y < b.y ? 1 : -1;
        if (wind < 0) { const VvPoint t = a; a = b; b = t; }
        const unsigned first = sample(a.y + dy, rows, crisp), last = sample(b.y + dy, rows, crisp);
        if (first >= last) continue;
        const Edge e = {a.x + dx, a.y + dy, (b.x - a.x) / (b.y - a.y), wind, first, last, starts[first]};
        edges[count++] = e;
        starts[first] = count;
        *cost += last - first;
    }
    return count;
}

bool vv_coverage_within(const VvOutline *o, bool even_odd, bool crisp, float dx, float dy, unsigned w,
                        unsigned h, uint8_t *mask, int64_t *work) {
    memset(mask, 0, (size_t)w * h);
    const unsigned rows = h * SAMPLES;
    const size_t room = ((size_t)w + 2 + rows + 1) * sizeof(int) + w / BLOCK + 2;
    Edge *edges = malloc(((size_t)o->count + 1) * (sizeof(*edges) + sizeof(Crossing)) + room);
    if (!edges) return false;
    Crossing *active = (Crossing *)(edges + o->count + 1);
    int *row = (int *)(active + o->count + 1);
    unsigned *starts = (unsigned *)(row + w + 2);
    const Line line = {row, (uint8_t *)(starts + rows + 1), crisp};
    memset(row, 0, room);
    int64_t cost = 0;
    const unsigned count = collect(o, crisp, dx, dy, rows, edges, starts, &cost);
    cost = 200 + cost * 3 + (int64_t)o->count * 10 + (int64_t)w * h / 8 + rows * 4;
    if (cost > *work) { *work = 0; free(edges); return false; }
    *work -= cost;
    unsigned live = 0;
    for (unsigned y = 0; y < h && count && *work > 0; ++y) {
        bool any = false;
        for (unsigned s = y * SAMPLES; s < (y + 1) * SAMPLES; ++s) {
            const float at = crisp ? (float)y + 0.5f : ((float)s + 0.5f) / (float)SAMPLES;
            unsigned kept = 0;
            for (unsigned i = 0; i < live; ++i) {
                const Edge *e = &edges[active[i].edge];
                if (e->last <= s) continue;
                active[kept++] = (Crossing){e->x0 + e->slope * (at - e->y0), active[i].edge};
            }
            for (unsigned i = starts[s]; i; i = edges[i - 1].next)
                active[kept++] = (Crossing){edges[i - 1].x0 + edges[i - 1].slope * (at - edges[i - 1].y0),
                    i - 1};
            live = kept;
            if (!live) continue;
            *work -= sort(active, live);
            span(line, active, edges, live, even_odd, (float)w);
            any = true;
        }
        if (any) settle(line, w, mask + (size_t)y * w);
    }
    free(edges);
    return *work > 0;
}
