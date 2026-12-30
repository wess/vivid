#include "path.h"

typedef struct { float x, y; } Vector;
typedef struct {
    VvOutline *out;
    VvPen pen;
    float r, step;
    bool begun, failed;
} Brush;

static void emit(Brush *b, float x, float y) {
    VvOutline *o = b->out;
    if (b->failed || !vv_reserve((void **)&o->points, &o->capacity, (size_t)o->count + 1, sizeof(*o->points),
                                 VV_MAX_POINTS)) { b->failed = true; return; }
    o->points[o->count++] = (VvPoint){.x = x, .y = y, .move = !b->begun};
    b->begun = true;
}

static Vector side(const Brush *b, Vector d) { return (Vector){d.y * b->r, -d.x * b->r}; }

static void arc(Brush *b, VvPoint p, Vector from, Vector to, float turn) {
    const float n = vv_clamp(ceilf(turn / b->step), 1, 256), a = turn / n;
    const float c = cosf(a), s = sinf(a);
    emit(b, p.x + from.x, p.y + from.y);
    for (unsigned i = 1; i < (unsigned)n; ++i) {
        from = (Vector){from.x * c - from.y * s, from.x * s + from.y * c};
        emit(b, p.x + from.x, p.y + from.y);
    }
    emit(b, p.x + to.x, p.y + to.y);
}

static void cap(Brush *b, VvPoint p, Vector d) {
    const Vector n = side(b, d), back = {-n.x, -n.y};
    if (b->pen.cap == VV_CAP_ROUND) { arc(b, p, n, back, 3.14159265f); return; }
    const float reach = b->pen.cap == VV_CAP_SQUARE ? b->r : 0;
    emit(b, p.x + n.x + d.x * reach, p.y + n.y + d.y * reach);
    emit(b, p.x + back.x + d.x * reach, p.y + back.y + d.y * reach);
}

static void join(Brush *b, VvPoint p, Vector d, Vector e, float before, float after) {
    const float cross = d.x * e.y - d.y * e.x, dot = d.x * e.x + d.y * e.y;
    const Vector n = side(b, d), m = side(b, e);
    const float tip = 1 / (1 + dot);
    if (cross < 0) {
        const float trim = b->r * -cross * tip;
        if (dot > 0 && trim * 2 < before && trim * 2 < after) {
            emit(b, p.x + (n.x + m.x) * tip, p.y + (n.y + m.y) * tip);
            return;
        }
        emit(b, p.x + n.x, p.y + n.y);
        emit(b, p.x, p.y);
        emit(b, p.x + m.x, p.y + m.y);
        return;
    }
    const float ratio = 2 * tip;
    const bool slight = dot > 0 && b->r * (sqrtf(ratio) - 1) < 0.03f;
    const bool sharp = b->pen.join == VV_JOIN_MITER || b->pen.join == VV_JOIN_CLIP;
    if (slight || (!p.smooth && sharp && dot > -0.9999f && ratio <= b->pen.miter * b->pen.miter))
        emit(b, p.x + (n.x + m.x) * tip, p.y + (n.y + m.y) * tip);
    else if (p.smooth || b->pen.join == VV_JOIN_ROUND) arc(b, p, n, m, fabsf(atan2f(cross, dot)));
    else if (b->pen.join == VV_JOIN_CLIP) {
        const float on = b->r * (b->pen.miter - sqrtf(fmaxf(1 + dot, 0) / 2)) / sqrtf((1 - dot) / 2);
        emit(b, p.x + n.x + d.x * on, p.y + n.y + d.y * on);
        emit(b, p.x + m.x - e.x * on, p.y + m.y - e.y * on);
    } else { emit(b, p.x + n.x, p.y + n.y); emit(b, p.x + m.x, p.y + m.y); }
}

static Vector toward(VvPoint a, VvPoint b, float *length) {
    const float x = b.x - a.x, y = b.y - a.y;
    *length = sqrtf(x * x + y * y);
    return *length > 0 ? (Vector){x / *length, y / *length} : (Vector){1, 0};
}

static void dot(Brush *b, VvPoint p) {
    if (b->pen.cap == VV_CAP_BUTT) return;
    b->begun = false;
    cap(b, p, (Vector){1, 0});
    cap(b, p, (Vector){-1, 0});
}

static void contour(Brush *b, const VvPoint *p, unsigned n) {
    const bool closed = p[n - 1].closed;
    while (n > 1 && closed && fabsf(p[n - 1].x - p[0].x) + fabsf(p[n - 1].y - p[0].y) < 1e-4f) n--;
    if (n < 2 || (n == 2 && p[0].x == p[1].x && p[0].y == p[1].y)) { dot(b, p[0]); return; }
    b->begun = false;
    for (unsigned pass = 0; pass < 2 && !b->failed; ++pass) {
#define AT(i) p[pass ? n - 1 - (i) : (i)]
        float before, after;
        Vector d = closed ? toward(AT(n - 1), AT(0), &before) : toward(AT(0), AT(1), &before);
        if (closed) b->begun = false;
        for (unsigned i = closed ? 0 : 1; i + !closed < n && !b->failed; ++i) {
            const Vector e = toward(AT(i), AT(i + 1 < n ? i + 1 : 0), &after);
            join(b, AT(i), d, e, before, after);
            d = e;
            before = after;
        }
        if (!closed) cap(b, AT(n - 1), d);
#undef AT
    }
}

static bool sweep(const VvOutline *in, VvPen pen, bool points, VvOutline *out) {
    Brush b = {.out = out, .pen = pen, .r = pen.width / 2};
    if (!(b.r > 0) || !isfinite(b.r)) return true;
    b.step = fmaxf(2 * acosf(vv_clamp(1 - 0.04f / b.r, 0.7f, 1)), 0.01f);
    for (unsigned from = 0, to; from < in->count && !b.failed; from = to) {
        for (to = from + 1; to < in->count && !in->points[to].move;) to++;
        if (points || to - from > 1 || in->points[from].closed) contour(&b, in->points + from, to - from);
    }
    return !b.failed;
}

bool vv_stroke(const VvOutline *in, VvPen pen, VvOutline *out) { return sweep(in, pen, false, out); }

void vv_stroke_outline(const VvOutline *in, float width, VvOutline *out) {
    sweep(in, (VvPen){.width = width, .cap = VV_CAP_ROUND, .join = VV_JOIN_ROUND}, true, out);
}
