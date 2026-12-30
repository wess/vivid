#include "path.h"

static bool push(VvOutline *o, float x, float y, bool move, bool smooth) {
    if (!vv_reserve((void **)&o->points, &o->capacity, (size_t)o->count + 1,
        sizeof(*o->points), VV_MAX_POINTS))
        return false;
    o->points[o->count++] = (VvPoint){.x = x, .y = y, .move = move, .smooth = smooth};
    return true;
}

static bool same(VvPoint p, float x, float y) { return fabsf(p.x - x) + fabsf(p.y - y) < 1e-4f; }

bool vv_outline_add(VvOutline *o, float x, float y, bool move, bool smooth) {
    VvPoint *last = o->count ? &o->points[o->count - 1] : NULL;
    if (move || !last) return push(o, x, y, true, false);
    if (last->move) return push(o, x, y, false, smooth);
    if (same(*last, x, y)) { last->smooth &= smooth; return true; }
    if (last[-1].move && same(last[-1], last->x, last->y)) {
        *last = (VvPoint){.x = x, .y = y, .smooth = smooth};
        return true;
    }
    return push(o, x, y, false, smooth);
}

void vv_outline_transform(VvOutline *o, VvMatrix m) {
    for (unsigned i = 0; i < o->count; ++i) {
        VvPoint *p = &o->points[i];
        const float x = m.a * p->x + m.c * p->y + m.e, y = m.b * p->x + m.d * p->y + m.f;
        p->x = vv_clamp(x, -1e6f, 1e6f);
        p->y = vv_clamp(y, -1e6f, 1e6f);
    }
}

bool vv_outline_bounds(const VvOutline *o, VividRect *out) {
    float x0 = INFINITY, y0 = INFINITY, x1 = -INFINITY, y1 = -INFINITY;
    for (unsigned i = 0; i < o->count; ++i) {
        x0 = vv_min(o->points[i].x, x0); x1 = vv_max(o->points[i].x, x1);
        y0 = vv_min(o->points[i].y, y0); y1 = vv_max(o->points[i].y, y1);
    }
    *out = (VividRect){x0, y0, x1 - x0, y1 - y0};
    return o->count > 0;
}

static unsigned pieces(float bend) {
    const float n = ceilf(sqrtf(bend * 0.9f));
    return n < 1 || !isfinite(n) ? 1 : n > 64 ? 64 : (unsigned)n;
}

bool vv_flatten(const VividPath *p, float scale, VvOutline *out) {
    const float *v = p->values;
    float x = 0, y = 0, sx = 0, sy = 0;
    bool ok = !p->failed, open = false;
    for (unsigned i = 0; i < p->verb_count && ok; ++i) {
        const VvVerb verb = (VvVerb)p->verbs[i];
        if (verb != VV_MOVE_TO && verb != VV_CLOSE_PATH && !open) {
            ok = vv_outline_add(out, x, y, true, false);
            open = true;
        }
        if (verb == VV_MOVE_TO || verb == VV_LINE_TO) {
            x = v[0] * scale; y = v[1] * scale;
            if (verb == VV_MOVE_TO) { sx = x; sy = y; }
            ok = ok && vv_outline_add(out, x, y, verb == VV_MOVE_TO, false);
            open = true;
            v += 2;
        } else if (verb == VV_QUAD_TO || verb == VV_CUBIC_TO) {
            const bool cubic = verb == VV_CUBIC_TO;
            float ax = v[0] * scale, ay = v[1] * scale, bx = v[2] * scale,
                by = v[3] * scale, ex = bx, ey = by;
            if (cubic) { ex = v[4] * scale; ey = v[5] * scale; }
            else {
                bx = ex + (ax - ex) * 2 / 3; by = ey + (ay - ey) * 2 / 3;
                ax = x + (ax - x) * 2 / 3; ay = y + (ay - y) * 2 / 3;
            }
            const float bend = fmaxf(fabsf(x - 2 * ax + bx) + fabsf(y - 2 * ay + by),
                                     fabsf(ax - 2 * bx + ex) + fabsf(ay - 2 * by + ey)) * 3;
            const unsigned n = pieces(bend);
            for (unsigned k = 1; k < n && ok; ++k) {
                const float t = (float)k / (float)n, u = 1 - t;
                const float c0 = u * u * u, c1 = 3 * u * u * t, c2 = 3 * u * t * t, c3 = t * t * t;
                ok = vv_outline_add(out, c0 * x + c1 * ax + c2 * bx + c3 * ex,
                                    c0 * y + c1 * ay + c2 * by + c3 * ey, false, true);
            }
            ok = ok && vv_outline_add(out, ex, ey, false, false);
            x = ex; y = ey;
            v += cubic ? 6 : 4;
        } else if (open) {
            ok = vv_outline_add(out, sx, sy, false, false);
            if (ok) out->points[out->count - 1].closed = true;
            x = sx; y = sy;
            open = false;
        }
    }
    return ok;
}
