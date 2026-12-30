#include "filter.h"

typedef struct { float x, y, z; } Vector;
typedef struct {
    uint8_t kind;
    bool shiny;
    Vector at, axis;
    float height, constant, power, focus, cone;
    float color[3];
    const float *table;
} Light;
enum { STEPS = 4096 };

static float dot(Vector a, Vector b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static Vector unit(Vector v) {
    const float n = sqrtf(dot(v, v));
    return n > 0 ? (Vector){v.x / n, v.y / n, v.z / n} : v;
}

static inline Vector normal(const uint32_t *p, ptrdiff_t row, bool left, bool top, bool right,
                            bool bottom, float height) {
#define A(x, y) ((float)(p[(y) * row + (x)] >> 24))
    const int l = left ? 0 : -1, r = right ? 0 : 1, t = top ? 0 : -1, b = bottom ? 0 : 1;
    const float up = top ? 0 : 1, low = bottom ? 0 : 1, west = left ? 0 : 1, east = right ? 0 : 1;
    const float x = up * (A(r, t) - A(l, t)) + 2 * (A(r, 0) - A(l, 0)) + low * (A(r, b) - A(l, b));
    const float y = west * (A(l, b) - A(l, t)) + 2 * (A(0, b) - A(0, t)) + east * (A(r, b) - A(r, t));
#undef A
    const float by = height * 2 / 255;
    return (Vector){-x * by / ((2 + up + low) * (west + east)),
        -y * by / ((2 + west + east) * (up + low)), 1};
}

static uint32_t shade(const Light *k, Vector n, Vector to) {
    float much = 1, most = 0, lit;
    if (k->kind == VV_FE_SPOT) {
        const float along = -dot(to, k->axis);
        much = along > 0 && along >= k->cone ? k->focus == 1 ? along : powf(along, k->focus) : 0;
    }
    if (k->shiny) {
        const Vector h = {to.x, to.y, to.z + 1};
        const float size = dot(n, n) * dot(h, h), at = size > 0 ? vv_clamp(dot(n, h) / sqrtf(size), 0, 1) *
            (STEPS - 1) : 0;
        const unsigned i = (unsigned)at;
        lit = k->constant * (k->table[i] + (k->table[i + 1] - k->table[i]) * (at - (float)i));
    } else lit = k->constant * dot(n, to) / sqrtf(dot(n, n));
    uint8_t out[4] = {0, 0, 0, 255};
    for (unsigned i = 0; i < 3; ++i) {
        out[i] = (uint8_t)(vv_clamp(k->color[i] * much * lit, 0, 255) + 0.5f);
        most = vv_max(most, (float)out[i]);
    }
    if (k->shiny) out[3] = (uint8_t)most;
    return vv_pack_pixel(out);
}

static bool read(VvFilter *f, const VvStep *step, Light *k) {
    const VvSvgDoc *doc = f->c->doc;
    unsigned node = doc->nodes[step->node].first;
    while (node && doc->nodes[node].tag != VV_FE_DISTANT && doc->nodes[node].tag != VV_FE_POINT &&
            doc->nodes[node].tag != VV_FE_SPOT) {
        if (!vv_spend(doc, 5)) return false;
        node = doc->nodes[node].next;
    }
    if (!node) return false;
#define GET(from, name, otherwise) vv_fe_number(f, from, name, otherwise)
    k->kind = doc->nodes[node].tag;
    k->shiny = step->tag == VV_FE_SPECULAR;
    k->height = GET(step->node, VV_AT_SURFACE_SCALE, 1);
    k->constant = GET(step->node, k->shiny ? VV_AT_SPECULAR : VV_AT_DIFFUSE, 1);
    k->power = GET(step->node, VV_AT_SPECULAR_EXPONENT, 1);
    if (k->shiny && !(k->power >= 1 && k->power <= 128)) return false;
    const uint32_t color = vv_glow_pixel(f, &step->glow, step->linear);
    for (unsigned i = 0; i < 3; ++i) k->color[i] = (float)(color >> i * 8 & 255);
    if (k->kind == VV_FE_DISTANT) {
        const float by = 3.14159265f / 180, a = GET(node, VV_AT_AZIMUTH, 0) * by,
            e = GET(node, VV_AT_ELEVATION, 0) * by;
        k->at = (Vector){cosf(a) * cosf(e), sinf(a) * cosf(e), sinf(e)};
        return true;
    }
    const VvMatrix m = f->s->matrix;
    const float deep = hypotf(m.a, m.d) / sqrtf(2);
    const float x = GET(node, VV_AT_X, 0), y = GET(node, VV_AT_Y, 0);
    k->at = (Vector){m.a * x + m.c * y + m.e, m.b * x + m.d * y + m.f, GET(node, VV_AT_Z, 0) * deep};
    if (k->kind == VV_FE_POINT) return true;
    const float px = GET(node, VV_AT_POINTS_X, 0), py = GET(node, VV_AT_POINTS_Y, 0);
    const Vector to = {m.a * px + m.c * py + m.e, m.b * px + m.d * py + m.f,
        GET(node, VV_AT_POINTS_Z, 0) * deep};
    k->axis = unit((Vector){to.x - k->at.x, to.y - k->at.y, to.z - k->at.z});
    k->focus = GET(node, VV_AT_SPECULAR_EXPONENT, 1);
    if (!(k->focus >= 0)) k->focus = 1;
    float cone;
    k->cone = vv_fe_numbers(f, node, VV_AT_CONE, &cone, 1) ? cosf(cone * 3.14159265f / 180) : 0;
#undef GET
    return true;
}

static void draw(const VvFilter *f, const Light *k, const VvLayer *from, VvBounds t, VvLayer *out) {
    const VvBounds w = f->whole, r = f->reach;
    const ptrdiff_t row = vv_wide(from->box);
    const bool same = k->kind == VV_FE_DISTANT;
    const uint32_t flat = same ? shade(k, (Vector){0, 0, 1}, k->at) : 0;
    for (int y = t.top; y < t.bottom; ++y) {
        const uint32_t *p = vv_layer_at(from, t.left, y);
        uint32_t *to = vv_layer_at(out, t.left, y);
        const bool top = y == w.top || y == r.top, bottom = y == w.bottom - 1 || y == r.bottom - 1;
        for (int x = t.left; x < t.right; ++x, ++p, ++to) {
            const Vector n = normal(p, row, x == w.left || x == r.left, top, x == w.right - 1 ||
                x == r.right - 1, bottom, k->height);
            if (same && n.x == 0 && n.y == 0) { *to = flat; continue; }
            Vector light = k->at;
            if (!same)
                light = unit((Vector){light.x - (float)x, light.y - (float)y,
                    light.z - (float)(*p >> 24) / 255 * k->height});
            *to = shade(k, n, light);
        }
    }
}

bool vv_fe_light(VvFilter *f, const VvStep *step, const VvStage *from, VvStage *out) {
    Light k = {0};
    float *table = NULL;
    if (!vv_stage_open(f, out) || !vv_spend(f->c->doc, 1000)) return false;
    out->linear = step->linear;
    if (vv_wide(f->whole) < 3 || vv_high(f->whole) < 3 || vv_wide(f->reach) < 2 ||
            vv_high(f->reach) < 2 || !read(f, step, &k)) return true;
    const VvBounds t = vv_bounds_overlap(step->need, f->reach);
    if (!vv_stage_spend(f, t,
            (k.shiny ? 18 : 11) + (k.kind == VV_FE_SPOT ? 8 : k.kind == VV_FE_POINT ? 3 : 0))) return false;
    if (k.shiny) {
        if (!vv_spend(f->c->doc, 40000) || !(table = malloc((STEPS + 1) * sizeof(*table)))) return false;
        for (unsigned i = 0; i <= STEPS; ++i) table[i] = powf((float)i / (STEPS - 1), k.power);
        k.table = table;
    }
    draw(f, &k, &from->layer, t, &out->layer);
    free(table);
    out->layer.touched = t;
    return true;
}
