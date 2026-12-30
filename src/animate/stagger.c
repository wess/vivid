#include "animate.h"

typedef struct { float x, y; } Cell;

static Cell cell(const VividStagger *s, size_t i) {
    return s->columns ? (Cell){(float)(i % s->columns), (float)(i / s->columns)} : (Cell){(float)i, 0};
}

static Cell origin(const VividStagger *s, size_t total) {
    const Cell last = cell(s, total - 1);
    const float right = last.y > 0 ? (float)(s->columns - 1) : last.x;
    switch (s->from) {
        case VV_FROM_LAST: return last;
        case VV_FROM_CENTER: return (Cell){right / 2, last.y / 2};
        case VV_FROM_INDEX: return cell(s, s->index);
        default: return (Cell){0, 0};
    }
}

static float distance(const VividStagger *s, Cell a, Cell from) {
    const float x = fabsf(a.x - from.x), y = fabsf(a.y - from.y);
    return s->axis == VV_AXIS_X ? x : s->axis == VV_AXIS_Y ? y : hypotf(x, y);
}

static float farthest(const VividStagger *s, size_t total) {
    const Cell from = origin(s, total), end = cell(s, total - 1);
    float most = fmaxf(distance(s, (Cell){0, 0}, from), distance(s, end, from));
    if (s->columns && total > s->columns) {
        const float right = (float)(s->columns - 1);
        const float full = total % s->columns ? end.y - 1 : end.y;
        most = fmaxf(most,
            fmaxf(distance(s, (Cell){right, 0}, from), distance(s, (Cell){right, full}, from)));
        most = fmaxf(most, distance(s, (Cell){0, end.y}, from));
    }
    return most;
}

static float weight(const VividStagger *s, size_t i, size_t total) {
    const float most = farthest(s, total);
    if (!(most > 0)) return 0;
    float t = vv_clamp(distance(s, cell(s, i), origin(s, total)) / most, 0, 1);
    if (s->reversed) t = 1 - t;
    return s->ease || s->curve.kind ? vv_curved(s->curve, s->ease, t) : t;
}

float vivid_stagger(const VividStagger *s, size_t i, size_t total) {
    return s && total ? s->start + weight(s, i, total) * farthest(s, total) * s->step : 0;
}

float vivid_stagger_length(const VividStagger *s, size_t total) {
    return s && total ? s->start + farthest(s, total) * s->step : 0;
}

float vivid_stagger_value(const VividStagger *s, size_t i, size_t total, float from, float to) {
    return s && total ? from + (to - from) * weight(s, i, total) : from;
}
