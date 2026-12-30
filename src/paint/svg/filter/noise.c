#include "filter.h"

/* The noise of the SVG standard, with the same numbers. */
enum { SIZE = 256, FAR = 4096 };
typedef struct { uint16_t order[SIZE * 2 + 2]; float x[SIZE * 2 + 2][4], y[SIZE * 2 + 2][4]; } Lattice;
typedef struct { bool on; int wide, high, x, y; } Seam;

static int32_t next(int32_t seed) {
    const int32_t v = 16807 * (seed % 127773) - 2836 * (seed / 127773);
    return v <= 0 ? v + INT32_MAX : v;
}

static void prepare(Lattice *l, float from) {
    int32_t seed = (int32_t)vv_clamp(truncf(from), -2147483500.0f, 2147483500.0f);
    if (seed <= 0) seed = -(seed % (INT32_MAX - 1)) + 1;
    if (seed > INT32_MAX - 1) seed = INT32_MAX - 1;
    for (unsigned c = 0; c < 4; ++c)
        for (unsigned i = 0; i < SIZE; ++i) {
            l->order[i] = (uint16_t)i;
            seed = next(seed);
            const float x = (float)(seed % (2 * SIZE) - SIZE);
            seed = next(seed);
            const float y = (float)(seed % (2 * SIZE) - SIZE), long_ = sqrtf(x * x + y * y);
            l->x[i][c] = long_ > 0 ? x / long_ : 0;
            l->y[i][c] = long_ > 0 ? y / long_ : 0;
        }
    for (unsigned i = SIZE; --i > 0;) {
        const uint16_t k = l->order[i];
        seed = next(seed);
        l->order[i] = l->order[seed % SIZE];
        l->order[seed % SIZE] = k;
    }
    for (unsigned i = 0; i < SIZE + 2; ++i) {
        l->order[SIZE + i] = l->order[i];
        memcpy(l->x[SIZE + i], l->x[i], sizeof(l->x[i]));
        memcpy(l->y[SIZE + i], l->y[i], sizeof(l->y[i]));
    }
}

typedef struct { unsigned a, b; float in, curve; } Cell;

static inline Cell cell(double at, bool seam, int wrap, int size) {
    const double t = at + FAR;
    int a = (int)(t < -1e9 ? -1e9 : t < 1e9 ? t : 1e9), b = a + 1;
    const float in = (float)(t - (double)a);
    if (seam && a >= wrap) a -= size;
    if (seam && b >= wrap) b -= size;
    return (Cell){(unsigned)a & (SIZE - 1), (unsigned)b & (SIZE - 1), in, in * in * (3 - 2 * in)};
}

static inline void add(const Lattice *l, Cell x, Cell y, float share, bool fractal, float out[4]) {
    const unsigned i = l->order[x.a], j = l->order[x.b];
    const unsigned a = l->order[i + y.a], b = l->order[j + y.a], c = l->order[i + y.b], d = l->order[j + y.b];
    for (unsigned k = 0; k < 4; ++k) {
        const float u = x.in * l->x[a][k] + y.in * l->y[a][k],
            v = (x.in - 1) * l->x[b][k] + y.in * l->y[b][k];
        const float w = x.in * l->x[c][k] + (y.in - 1) * l->y[c][k],
            z = (x.in - 1) * l->x[d][k] + (y.in - 1) * l->y[d][k];
        const float top = u + x.curve * (v - u), low = w + x.curve * (z - w),
            all = top + y.curve * (low - top);
        out[k] += (fractal ? all : fabsf(all)) * share;
    }
}

static double fit(double frequency, double size) {
    if (!(frequency > 0) || !(size > 0)) return frequency;
    const double low = floor(size * frequency) / size, high = ceil(size * frequency) / size;
    return low > 0 && frequency / low < high / frequency ? low : high;
}

typedef struct { double x, y, fx, fy; unsigned octaves; bool fractal; Seam seam; } Noise;

static uint32_t pixel(const Lattice *l, const Noise *n, double x, double y) {
    float v[4] = {0}, share = 1;
    Seam s = n->seam;
    x *= n->fx;
    y *= n->fy;
    for (unsigned i = 0; i < n->octaves; ++i, x *= 2, y *= 2, share /= 2) {
        add(l, cell(x, s.on, s.x, s.wide), cell(y, s.on, s.y, s.high), share, n->fractal, v);
        s.wide *= 2;
        s.high *= 2;
        s.x = 2 * s.x - FAR;
        s.y = 2 * s.y - FAR;
    }
    const float alpha = vv_clamp(n->fractal ? (v[3] + 1) / 2 : v[3], 0, 1);
    uint8_t out[4] = {0, 0, 0, (uint8_t)(alpha * 255 + 0.5f)};
    for (unsigned i = 0; i < 3; ++i)
        out[i] = (uint8_t)(vv_clamp(n->fractal ? (v[i] + 1) / 2 : v[i], 0, 1) * alpha * 255 + 0.5f);
    return vv_pack_pixel(out);
}

static bool read(const VvFilter *f, const VvStep *step, Noise *n) {
    float frequency[2] = {0};
    const unsigned node = step->node;
    if (vv_fe_numbers(f, node, VV_AT_FREQUENCY, frequency, 2) == 1) frequency[1] = frequency[0];
    if (!(frequency[0] >= 0) || !(frequency[1] >= 0)) frequency[0] = frequency[1] = 0;
    const float octaves = roundf(vv_fe_number(f, node, VV_AT_OCTAVES, 1));
    *n = (Noise){.fx = frequency[0], .fy = frequency[1],
        .octaves = (unsigned)vv_clamp(octaves, 0, VV_FILTER_OCTAVES),
        .fractal = vv_is(vv_svg_get(f->c->doc, node, VV_AT_TYPE), "fractalNoise")};
    if (!vv_is(vv_svg_get(f->c->doc, node, VV_AT_STITCH), "stitch")) return true;
    const VividRect r = step->area;
    n->fx = fit(n->fx, r.w);
    n->fy = fit(n->fy, r.h);
    const double wide = r.w * n->fx + 0.5, high = r.h * n->fy + 0.5, x = r.x * n->fx + FAR + wide,
        y = r.y * n->fy + FAR + high;
    const double most = 1 << 20;
    n->seam = (Seam){wide < most && high < most && fabs(x) < most && fabs(y) < most, 0, 0, 0, 0};
    if (n->seam.on) n->seam = (Seam){true, (int)wide, (int)high, (int)x, (int)y};
    return true;
}

bool vv_fe_noise(VvFilter *f, const VvStep *step, VvStage *out) {
    Noise n;
    if (!vv_stage_open(f, out)) return false;
    out->linear = step->linear;
    if (!read(f, step, &n) || !(f->sx > 0) || !(f->sy > 0)) return true;
    vv_tinge(f, true);
    const VvBounds t = vv_bounds_overlap(step->need, f->reach);
    Lattice *l = vv_stage_spend(f, t, 5 + (int64_t)n.octaves * 5) &&
        vv_spend(f->c->doc, 20000) ? malloc(sizeof(*l)) : NULL;
    if (!l) return false;
    prepare(l, vv_fe_number(f, step->node, VV_AT_SEED, 0));
    const VvMatrix m = f->s->matrix;
    for (int y = t.top; y < t.bottom; ++y) {
        uint32_t *to = vv_layer_at(&out->layer, t.left, y);
        const double at = ((double)y - (double)m.f) / (double)f->sy;
        for (int x = t.left; x < t.right; ++x)
            *to++ = pixel(l, &n, ((double)x - (double)m.e) / (double)f->sx, at);
    }
    free(l);
    out->layer.touched = t;
    return true;
}
