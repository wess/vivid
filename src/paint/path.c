#include "path.h"

enum { VALUES = 1 << 22 };

VividPath *vivid_path(void) { return calloc(1, sizeof(VividPath)); }

void vivid_path_free(VividPath *p) {
    if (!p) return;
    free(p->verbs);
    free(p->values);
    free(p);
}

void vivid_path_clear(VividPath *p) {
    if (!p) return;
    p->verb_count = p->value_count = 0;
    p->x = p->y = p->start_x = p->start_y = 0;
    p->failed = false;
}

static void add(VividPath *p, VvVerb verb, const float *values, unsigned count) {
    if (!p || p->failed) return;
    for (unsigned i = 0; i < count; ++i) if (!(fabsf(values[i]) < 1e6f)) { p->failed = true; return; }
    if (!vv_reserve((void **)&p->verbs, &p->verb_capacity, (size_t)p->verb_count + 1, 1, VALUES) ||
        !vv_reserve((void **)&p->values, &p->value_capacity, (size_t)p->value_count + count,
                    sizeof(float), VALUES)) { p->failed = true; return; }
    p->verbs[p->verb_count++] = (uint8_t)verb;
    if (count) {
        memcpy(p->values + p->value_count, values, count * sizeof(float));
        p->value_count += count;
        p->x = values[count - 2];
        p->y = values[count - 1];
    }
}

void vivid_path_move(VividPath *p, float x, float y) {
    add(p, VV_MOVE_TO, (float[]){x, y}, 2);
    if (p) { p->start_x = x; p->start_y = y; }
}

void vivid_path_line(VividPath *p, float x, float y) { add(p, VV_LINE_TO, (float[]){x, y}, 2); }
void vivid_path_quad(VividPath *p, float cx, float cy, float x, float y) {
    add(p, VV_QUAD_TO, (float[]){cx, cy, x, y}, 4);
}

void vivid_path_cubic(VividPath *p, float ax, float ay, float bx, float by, float x, float y) {
    add(p, VV_CUBIC_TO, (float[]){ax, ay, bx, by, x, y}, 6);
}

void vivid_path_close(VividPath *p) {
    if (!p || !p->verb_count) return;
    add(p, VV_CLOSE_PATH, NULL, 0);
    p->x = p->start_x;
    p->y = p->start_y;
}

/* In doubles, because the fourth power of a float can be infinite or zero. */
void vivid_path_arc(VividPath *p, float rx, float ry, float turn, bool large, bool sweep, float x, float y) {
    if (!p) return;
    const double x0 = p->x, y0 = p->y, pi = 3.14159265358979;
    double w = fabs((double)rx), h = fabs((double)ry);
    if (!(w > 1e-4) || !(h > 1e-4) || (p->x == x && p->y == y) || !isfinite(turn)) {
        vivid_path_line(p, x, y);
        return;
    }
    const double phi = turn * pi / 180, c = cos(phi), s = sin(phi);
    const double dx = (x0 - x) / 2, dy = (y0 - y) / 2;
    const double px = c * dx + s * dy, py = -s * dx + c * dy;
    const double grow = px * px / (w * w) + py * py / (h * h);
    if (grow > 1) { w *= sqrt(grow); h *= sqrt(grow); }
    const double b = w * w * py * py + h * h * px * px, a = w * w * h * h - b;
    const double k = (large == sweep ? -1 : 1) * sqrt(fmax(0, a / b));
    const double ux = k * w * py / h, uy = -k * h * px / w;
    const double cx = c * ux - s * uy + (x0 + x) / 2, cy = s * ux + c * uy + (y0 + y) / 2;
    const double from = atan2((py - uy) / h, (px - ux) / w), to = atan2((-py - uy) / h, (-px - ux) / w);
    double span = to - from;
    if (sweep && span < 0) span += 2 * pi;
    if (!sweep && span > 0) span -= 2 * pi;
    if (!isfinite(span)) { p->failed = true; return; }
    if (fabs(span) < 1e-6 || (!large && fabs(span) > pi + 1e-3)) { vivid_path_line(p, x, y); return; }
    const unsigned parts = (unsigned)fmax(1, ceil(fabs(span) / 1.5708 - 1e-3));
    const double step = span / parts, t = 4.0 / 3 * tan(step / 4);
    for (unsigned i = 0; i < parts; ++i) {
        const double u = from + step * i, v = u + step, cu = cos(u), su = sin(u), cv = cos(v), sv = sin(v);
        const double ax = w * (cu - t * su), ay = h * (su + t * cu);
        const double bx = w * (cv + t * sv), by = h * (sv - t * cv), ex = w * cv, ey = h * sv;
        const bool last = i + 1 == parts;
        vivid_path_cubic(p, (float)(cx + c * ax - s * ay), (float)(cy + s * ax + c * ay),
                         (float)(cx + c * bx - s * by), (float)(cy + s * bx + c * by),
                         last ? x : (float)(cx + c * ex - s * ey), last ? y : (float)(cy + s * ex + c * ey));
    }
}

VvMatrix vv_matrix(VvMatrix m, VvMatrix n) {
    return (VvMatrix){m.a * n.a + m.c * n.b, m.b * n.a + m.d * n.b, m.a * n.c + m.c * n.d,
                      m.b * n.c + m.d * n.d, m.a * n.e + m.c * n.f + m.e, m.b * n.e + m.d * n.f + m.f};
}

bool vv_matrix_invert(VvMatrix m, VvMatrix *out) {
    const double a = m.a, b = m.b, c = m.c, d = m.d, k = 1 / (a * d - b * c);
    *out = (VvMatrix){(float)(d * k), (float)(-b * k), (float)(-c * k), (float)(a * k),
                      (float)((c * m.f - d * m.e) * k), (float)((b * m.e - a * m.f) * k)};
    return isfinite(k) && isfinite(out->a) && isfinite(out->b) && isfinite(out->c) && isfinite(out->d) &&
           isfinite(out->e) && isfinite(out->f);
}

float vv_matrix_scale(VvMatrix m) {
    const float p = (m.a * m.a + m.b * m.b + m.c * m.c + m.d * m.d) / 2;
    const float q = (m.a * m.a + m.b * m.b - m.c * m.c - m.d * m.d) / 2, r = m.a * m.c + m.b * m.d;
    return sqrtf(p + sqrtf(q * q + r * r));
}

void vv_path_transform(VividPath *p, VvMatrix m) {
    for (unsigned i = 0; i + 1 < p->value_count; i += 2) {
        const float x = p->values[i], y = p->values[i + 1];
        p->values[i] = m.a * x + m.c * y + m.e;
        p->values[i + 1] = m.b * x + m.d * y + m.f;
    }
}

static void widen(float *low, float *high, float v) { *low = fminf(*low, v); *high = fmaxf(*high, v); }

static void turns(float *low, float *high, float a, float b, float c, float d) {
    widen(low, high, d);
    if (b >= *low && b <= *high && c >= *low && c <= *high) return;
    const float k = d - a + 3 * (b - c), l = 2 * (a - 2 * b + c), m = b - a;
    /* This form of the roots stays exact when k is almost nothing. */
    const float q = -(l + copysignf(sqrtf(fmaxf(l * l - 4 * k * m, 0)), l)) / 2;
    const float at[2] = {q / k, m / q};
    for (unsigned i = 0; i < 2; ++i) {
        const float t = at[i], u = 1 - t;
        if (t > 0 && t < 1)
            widen(low, high, u * u * u * a + 3 * u * u * t * b + 3 * u * t * t * c + t * t * t * d);
    }
}

bool vv_path_bounds(const VividPath *p, VividRect *out) {
    float x0 = INFINITY, y0 = INFINITY, x1 = -INFINITY, y1 = -INFINITY, x = 0, y = 0;
    const float *v = p->values;
    for (unsigned i = 0; i < p->verb_count; ++i) {
        const VvVerb verb = (VvVerb)p->verbs[i];
        if (verb == VV_CLOSE_PATH) continue;
        if (verb == VV_MOVE_TO || verb == VV_LINE_TO) { widen(&x0, &x1, v[0]); widen(&y0, &y1, v[1]); }
        else if (verb == VV_CUBIC_TO) {
            turns(&x0, &x1, x, v[0], v[2], v[4]);
            turns(&y0, &y1, y, v[1], v[3], v[5]);
        } else {
            turns(&x0, &x1, x, x + (v[0] - x) * 2 / 3, v[2] + (v[0] - v[2]) * 2 / 3, v[2]);
            turns(&y0, &y1, y, y + (v[1] - y) * 2 / 3, v[3] + (v[1] - v[3]) * 2 / 3, v[3]);
        }
        v += verb == VV_CUBIC_TO ? 6 : verb == VV_QUAD_TO ? 4 : 2;
        x = v[-2]; y = v[-1];
    }
    *out = (VividRect){x0, y0, x1 - x0, y1 - y0};
    return !p->failed && x1 >= x0 && y1 >= y0;
}

uint64_t vv_path_hash(const VividPath *p) {
    return vv_hash(vv_hash(7, p->verbs, p->verb_count), p->values, p->value_count * sizeof(float));
}
