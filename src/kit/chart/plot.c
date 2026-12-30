#include "chart.h"

VividText vv_chart_text(const VvChart *c, const char *text) {
    return (VividText){.text = text, .font = c->font, .size = 11, .line_height = 1.3f};
}

VvPlot vv_chart_plot(Vivid *ui, const VvChart *c, VividRect r) {
    const float line = 15, top = c->values ? line + 4 : 6, bottom = c->names ? line + 7 : 4;
    VvPlot p = {.rect = {r.x, r.y + top, r.w, fmaxf(1, r.h - top - bottom)}};
    p.scale = vivid_chart_axis(c->low, c->high, (int)vv_clamp(p.rect.h / 40 + 1, 2, 7));
    if (!c->axis) {
        const float edge = c->form == VV_BARS ? 0 : fmaxf(2, c->dots ? 5 : c->stroke);
        p.rect.x += edge;
        p.rect.w = fmaxf(1, p.rect.w - 2 * edge);
        return p;
    }
    float wide = 0;
    for (int i = 0; i < p.scale.count; ++i) {
        const VividText text = vv_chart_text(c, vivid_chart_label(ui, &p.scale, vivid_chart_tick(&p.scale, i),
            c->prefix, c->suffix));
        wide = fmaxf(wide, vivid_measure(ui, &text, 0).w);
    }
    wide = fminf(ceilf(wide) + 8, r.w / 2);
    p.rect.x += wide;
    p.rect.w = fmaxf(1, p.rect.w - wide - (c->form == VV_BARS ? 0 : 6));
    return p;
}

float vv_chart_y(const VvPlot *p, double value) {
    const double span = p->scale.high - p->scale.low;
    const double at = span > 0 ? (vv_chart_safe(value) - p->scale.low) / span : 0;
    return p->rect.y + p->rect.h * (1 - (float)fmax(-0.5, fmin(at, 1.5)));
}

size_t vv_chart_pick(const VvChart *c, size_t position) {
    size_t low = 0, high = c->pick_count;
    if (c->pick_count == c->count) return position < c->count ? position : c->count - 1;
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        if (c->picks[middle] < position) low = middle + 1; else high = middle;
    }
    if (low == c->pick_count) return low - 1;
    return low && position - c->picks[low - 1] < c->picks[low] - position ? low - 1 : low;
}

float vv_chart_x(const VvChart *c, const VvPlot *p, size_t position) {
    if (c->form == VV_BARS)
        return p->rect.x + p->rect.w * ((float)vv_chart_pick(c, position) + 0.5f) / (float)c->pick_count;
    if (c->count < 2) return p->rect.x + p->rect.w / 2;
    return p->rect.x + p->rect.w * (float)((double)position / (double)(c->count - 1));
}

size_t vv_chart_at(const VvChart *c, const VvPlot *p, float x) {
    const double at = vv_clamp((x - p->rect.x) / p->rect.w, 0, 1);
    if (!c->count) return 0;
    if (c->form == VV_BARS) {
        const size_t slot = (size_t)(at * (double)c->pick_count);
        return c->picks[slot < c->pick_count ? slot : c->pick_count - 1];
    }
    const size_t position = (size_t)(at * (double)(c->count - 1) + 0.5);
    return position < c->count ? position : c->count - 1;
}
