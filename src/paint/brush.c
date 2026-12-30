#include "../internal.h"

static float sane(float v) { return isfinite(v) ? v : 0; }

void vv_brush(VvInstance *in, const VvBrush *b, VividRect area) {
    float *to = in->params[1] == VV_KIND_MASK ? in->borders : in->uv;
    if (b->hatch > 0 && isfinite(b->hatch)) {
        const float width = vv_clamp(b->hatch, 0.01f, 1e6f);
        to[2] = width;
        to[3] = b->gap > 0 && isfinite(b->gap) ? (width + fminf(b->gap, 1e6f)) * 1.41421356f : width * 4;
    }
    if (!b->gradient || !(area.w > 0) || !(area.h > 0) || !(in->rect.w > 0) || !(in->rect.h > 0)) return;
    const float a = sane(b->angle) * 3.14159265f / 180, x = sinf(a), y = cosf(a), reach = fabsf(x) + fabsf(y);
    const bool all = !(b->start != 0 || b->end != 0);
    const float start = all ? 0 : vv_clamp(sane(b->start), -100, 100),
        end = all ? 1 : vv_clamp(sane(b->end), -100, 100);
    const float length = end - start, over = 1 / (fabsf(length) < 1e-4f ? 1e-4f : length);
    const float dx = x / reach * over, dy = y / reach * over;
    const float off_x = in->rect.x + in->rect.w / 2 - area.x - area.w / 2;
    const float off_y = in->rect.y + in->rect.h / 2 - area.y - area.h / 2;
    const float across = dx * (in->rect.w / area.w), down = dy * (in->rect.h / area.h);
    const float offset = (0.5f - start) * over + dx * off_x / area.w + dy * off_y / area.h;
    if (!isfinite(across) || !isfinite(down) || !isfinite(offset)) return;
    to[0] = across;
    to[1] = down;
    in->offset = offset;
    in->params[3] += b->oklab ? 2 : 1;
}
