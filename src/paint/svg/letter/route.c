#include "letter.h"

void vv_letter_route_free(VvSvg *c, VvRoute *r) {
    vv_letter_free(c, r->lengths, r->capacity, sizeof(*r->lengths));
    free(r->points);
    *r = (VvRoute){0};
}

bool vv_letter_route(VvWriting *w, unsigned node, const VvStyle *s, VvRoute *out, float *start) {
    VvSvg *c = w->c;
    const unsigned target = vv_svg_find(c->doc, vv_reference(vv_svg_get(c->doc, node, VV_AT_HREF)));
    VvScratch *k = c->scratch;
    if (!target || (!k->path && !(k->path = vivid_path()))) return false;
    VvStyle base = vv_svg_initial;
    base.across = s->across;
    base.down = s->down;
    const VvStyle own = vv_svg_style(c->doc, target, &base);
    if (!vv_svg_outline(c, target, &own, k->path)) return false;
    vv_path_transform(k->path, own.matrix);
    const float scale = vv_clamp(vv_matrix_scale(s->matrix) * 4, 0.01f, 1000);
    VvOutline lines = {0};
    if (!vv_spend(c->doc, (int64_t)k->path->value_count * 60) || !vv_flatten(k->path, scale, &lines) ||
            !lines.count || !vv_letter_room(c, (void **)&out->lengths, &out->capacity, lines.count,
            sizeof(*out->lengths))) {
        free(lines.points);
        return false;
    }
    out->points = lines.points;
    out->count = lines.count;
    float all = 0;
    vv_spend(c->doc, (int64_t)lines.count * 10);
    for (unsigned i = 0; i < lines.count; ++i) {
        VvPoint *p = &out->points[i];
        p->x /= scale;
        p->y /= scale;
        if (i && !p->move) all += hypotf(p->x - p[-1].x, p->y - p[-1].y);
        out->lengths[i] = all;
    }
    out->all = all;
    const VvSlice offset = vv_svg_get(c->doc, node, VV_AT_START_OFFSET);
    const VvStyle whole = {.font = s->font, .across = all, .down = all};
    if (!vv_svg_length(offset, &whole, VV_OF_WIDTH, start)) *start = 0;
    return all > 0;
}

static VividPoint step(const VvRoute *r, unsigned i) {
    const VvPoint *p = &r->points[i];
    const float x = p->x - p[-1].x, y = p->y - p[-1].y, length = hypotf(x, y);
    return length > 0 ? (VividPoint){x / length, y / length} : (VividPoint){1, 0};
}

static VividPoint heading(const VvRoute *r, unsigned i, VividPoint own) {
    if (!r->points[i].smooth || !i || i + 1 >= r->count || r->points[i].move || r->points[i + 1].move)
        return own;
    const VividPoint a = step(r, i), b = step(r, i + 1);
    return (VividPoint){(a.x + b.x) / 2, (a.y + b.y) / 2};
}

bool vv_letter_along(const VvRoute *r, float at, VvMatrix *out) {
    *out = VV_IDENTITY;
    if (!(at >= 0) || !(at <= r->all) || r->count < 2) return false;
    unsigned low = 1, high = r->count - 1;
    while (low < high) {
        const unsigned middle = low + (high - low) / 2;
        if (r->lengths[middle] >= at) high = middle; else low = middle + 1;
    }
    while (low + 1 < r->count && r->points[low].move) low++;
    const VvPoint *p = &r->points[low];
    const float length = r->lengths[low] - r->lengths[low - 1],
        t = length > 0 ? vv_clamp((at - r->lengths[low - 1]) / length, 0, 1) : 0;
    const VividPoint own = step(r, low), a = heading(r, low - 1, own), b = heading(r, low, own);
    float x = a.x + (b.x - a.x) * t, y = a.y + (b.y - a.y) * t;
    const float n = hypotf(x, y);
    if (n > 0) { x /= n; y /= n; } else { x = own.x; y = own.y; }
    *out = (VvMatrix){x, y, -y, x, p[-1].x + (p->x - p[-1].x) * t, p[-1].y + (p->y - p[-1].y) * t};
    return true;
}
