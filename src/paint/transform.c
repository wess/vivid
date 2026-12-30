#include "path.h"

static bool within(float v) { return fabsf(v) < 1e6f; }

void vivid_path_transform(VividPath *p, VividMatrix m) {
    if (!p || p->failed) return;
    vv_path_transform(p, m);
    const float x = p->x, y = p->y, sx = p->start_x, sy = p->start_y;
    p->x = m.a * x + m.c * y + m.e;
    p->y = m.b * x + m.d * y + m.f;
    p->start_x = m.a * sx + m.c * sy + m.e;
    p->start_y = m.b * sx + m.d * sy + m.f;
    bool ok = within(p->x) && within(p->y) && within(p->start_x) && within(p->start_y);
    for (unsigned i = 0; i < p->value_count && ok; ++i) ok = within(p->values[i]);
    p->failed = !ok;
}

void vivid_path_translate(VividPath *p, float x, float y) {
    vivid_path_transform(p, (VividMatrix){1, 0, 0, 1, x, y});
}

void vivid_path_scale(VividPath *p, float x, float y) {
    vivid_path_transform(p, (VividMatrix){x, 0, 0, y, 0, 0});
}

void vivid_path_rotate(VividPath *p, float degrees) {
    const float a = degrees * 3.14159265f / 180, c = cosf(a), s = sinf(a);
    vivid_path_transform(p, (VividMatrix){c, s, -s, c, 0, 0});
}

void vivid_path_polygon(VividPath *p, const VividPoint *points, size_t count, bool closed) {
    if (!p || !points || !count) return;
    vivid_path_move(p, points[0].x, points[0].y);
    for (size_t i = 1; i < count && !p->failed; ++i) vivid_path_line(p, points[i].x, points[i].y);
    if (closed) vivid_path_close(p);
}

bool vivid_path_bounds(const VividPath *p, VividRect *out) {
    VividRect r;
    if (!p || !out || p->failed || !vv_path_bounds(p, &r)) return false;
    *out = r;
    return true;
}
