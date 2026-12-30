#include "path.h"

enum { MOST = 100000 };

typedef struct {
    const float *dashes;
    unsigned count, index;
    float left;
} Pattern;

static void next(Pattern *p) {
    p->index = (p->index + 1) % (p->count * 2);
    p->left = p->dashes[p->index % p->count];
}

static bool on(const Pattern *p) { return !(p->index & 1); }

static bool begin(VvOutline *out, const Pattern *p, float x, float y, float ux, float uy) {
    return vv_outline_add(out, x, y, true, false) &&
           (p->left > 0 || vv_outline_add(out, x + ux / 64, y + uy / 64, false, false));
}

static bool merge(VvOutline *out, unsigned first, unsigned second) {
    const unsigned n = second - first;
    for (unsigned i = first; i < second; ++i) {
        const VvPoint p = out->points[i];
        if (!vv_outline_add(out, p.x, p.y, false, p.smooth)) return false;
    }
    memmove(out->points + first, out->points + second, (out->count - second) * sizeof(*out->points));
    out->count -= n;
    return true;
}

static bool contour(const VvPoint *p, unsigned n, Pattern pattern, VvOutline *out) {
    const bool closed = p[n - 1].closed, started = on(&pattern);
    const unsigned first = out->count;
    unsigned second = 0;
    bool ok = true;
    for (unsigned i = 0; i + 1 < n && ok; ++i) {
        const VvPoint a = p[i], b = p[i + 1];
        const float dx = b.x - a.x, dy = b.y - a.y, length = sqrtf(dx * dx + dy * dy);
        const float ux = length > 0 ? dx / length : 1, uy = length > 0 ? dy / length : 0;
        float at = 0;
        if (!i && started) ok = begin(out, &pattern, a.x, a.y, ux, uy);
        while (ok && length - at > pattern.left) {
            at += pattern.left;
            const float x = a.x + ux * at, y = a.y + uy * at;
            if (on(&pattern) && pattern.left > 0) ok = vv_outline_add(out, x, y, false, false);
            next(&pattern);
            if (!on(&pattern)) continue;
            if (!second) second = out->count;
            ok = ok && begin(out, &pattern, x, y, ux, uy);
        }
        pattern.left -= length - at;
        if (ok && on(&pattern)) ok = vv_outline_add(out, b.x, b.y, false, b.smooth);
    }
    if (!ok || !closed || !started || !on(&pattern)) return ok;
    if (second) return merge(out, first, second);
    out->points[out->count - 1].closed = out->count - first > 1;
    return true;
}

bool vv_dash(const VvOutline *in, const float *dashes, unsigned count, float offset, VvOutline *out) {
    float total = 0, length = 0;
    for (unsigned i = 0; i < count; ++i) total += dashes[i];
    if (count & 1) total *= 2;
    if (!(total > 0) || !isfinite(total) || !isfinite(offset)) return false;
    for (unsigned i = 1; i < in->count; ++i)
        if (!in->points[i].move)
            length += hypotf(in->points[i].x - in->points[i - 1].x, in->points[i].y - in->points[i - 1].y);
    if (!(length / total * (float)count < (float)MOST)) return false;
    Pattern pattern = {dashes, count, 0, dashes[0]};
    offset = fmodf(offset, total);
    if (offset < 0) offset += total;
    for (unsigned i = 0; i < count * 2 && offset >= pattern.left; ++i) {
        offset -= pattern.left;
        next(&pattern);
    }
    pattern.left = fmaxf(0, pattern.left - offset);
    for (unsigned from = 0, to; from < in->count; from = to) {
        for (to = from + 1; to < in->count && !in->points[to].move;) to++;
        if (to - from > 1 && !contour(in->points + from, to - from, pattern, out)) return false;
    }
    return true;
}
