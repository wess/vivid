#include "chart.h"

float vv_chart_snap(const Vivid *ui, float at) {
    const float scale = fmaxf(1, vivid_scale(ui));
    return roundf(at * scale) / scale;
}

void vv_chart_ticks(Vivid *ui, const VvChart *c, const VvPlot *p) {
    const float pixel = 1 / fmaxf(1, vivid_scale(ui));
    for (int i = 0; i < p->scale.count; ++i) {
        const double value = vivid_chart_tick(&p->scale, i);
        const float y = vv_chart_snap(ui, vv_chart_y(p, value) - 0.5f);
        const bool base = value == 0 && c->form != VV_LINES;
        if (c->grid || base) vivid_draw_rect(ui, (VividRect){p->rect.x, y, p->rect.w, fmaxf(1, pixel)},
                                             base ? vivid_mix(c->lines, c->dimmed, 0.5f) : c->lines, 0);
        if (!c->axis) continue;
        const VividText text = vv_chart_text(c, vivid_chart_label(ui, &p->scale, value,
            c->prefix, c->suffix));
        const VividSize size = vivid_measure(ui, &text, 0);
        vivid_draw_text(ui, (VividPoint){p->rect.x - 8 - size.w, y - size.h / 2}, &text, 0, c->dimmed);
    }
}

static bool fits(const VvChart *c, const VvPlot *p, const float *wide, size_t step) {
    float before = -INFINITY;
    for (size_t i = 0; i < c->name_count; i += step) {
        if (!(wide[i] > 0)) continue;
        const float x = vv_chart_x(c, p, i * c->name_step);
        if (x - wide[i] / 2 < before + 8) return false;
        before = x + wide[i] / 2;
    }
    return true;
}

void vv_chart_names(Vivid *ui, const VvChart *c, const VvPlot *p, VividRect r) {
    float *wide = c->name_count ? vv_alloc(&ui->arena, c->name_count * sizeof(*wide)) : NULL;
    if (!wide) return;
    for (size_t i = 0; i < c->name_count; ++i) {
        const VividText text = vv_chart_text(c, c->names[i]);
        wide[i] = c->names[i] ? vivid_measure(ui, &text, 0).w : 0;
    }
    size_t step = 1;
    const float pitch = c->name_count > 1 ? fabsf(vv_chart_x(c, p, c->name_step) - vv_chart_x(c, p, 0)) :
        p->rect.w;
    const bool cut = c->name_count <= 12 && pitch >= 40 && !fits(c, p, wide, 1);
    while (!cut && step < c->name_count && !fits(c, p, wide, step)) step += step < 6 ? 1 : step / 4;
    const float y = p->rect.y + p->rect.h + 7;
    for (size_t i = 0; i < c->name_count; i += step) {
        if (!(wide[i] > 0)) continue;
        VividText text = vv_chart_text(c, c->names[i]);
        text.ellipsis = cut;
        const float w = cut ? fminf(wide[i], pitch - 8) : wide[i];
        const float x = vv_clamp(vv_chart_x(c, p, i * c->name_step) - w / 2, r.x, fmaxf(r.x, r.x + r.w - w));
        vivid_draw_text(ui, (VividPoint){x, y}, &text, cut ? w + 1 : 0, c->dimmed);
    }
}

enum { PLACED = 200 };
typedef struct { VividRect all[PLACED]; size_t count; } Placed;

static void put(Vivid *ui, const VvChart *c, const VvPlot *p, Placed *placed, float x, float y, double value,
                bool below, float room) {
    if (placed->count == PLACED) return;
    const VividText text = vv_chart_text(c, vivid_chart_value(ui, value, c->prefix, c->suffix));
    const VividSize size = vivid_measure(ui, &text, 0);
    if (size.w > room) return;
    const float right = p->rect.x + p->rect.w + 6 - size.w;
    const VividRect r = {vv_clamp(x - size.w / 2, p->rect.x, fmaxf(p->rect.x, right)),
        below ? y + 2 : y - size.h - 2, size.w, size.h};
    for (size_t i = 0; i < placed->count; ++i) {
        const VividRect *o = &placed->all[i];
        if (r.x < o->x + o->w + 4 && o->x < r.x + r.w + 4 && r.y < o->y + o->h && o->y < r.y + r.h) return;
    }
    placed->all[placed->count++] = r;
    vivid_draw_text(ui, (VividPoint){r.x, r.y}, &text, 0, c->text);
}

static void bars(Vivid *ui, const VvChart *c, const VvPlot *p, Placed *placed) {
    const size_t groups = c->stacked ? 1 : c->series_count;
    for (size_t i = 0; i < c->pick_count && placed->count < PLACED; ++i) {
        for (size_t g = 0; g < groups; ++g) {
            double low = c->series[g].low[i], high = c->series[g].high[i];
            for (size_t k = 1; c->stacked && k < c->series_count; ++k) {
                low = fmin(low, c->series[k].low[i]);
                high = fmax(high, c->series[k].high[i]);
            }
            const VividRect bar = vv_chart_bar(ui, c, p, i, g);
            const float x = bar.x + bar.w / 2,
                room = groups > 1 ? bar.w + 6 : fmaxf(bar.w + 6, p->rect.w / (float)c->pick_count - 4);
            if (high > 0) put(ui, c, p, placed, x, vv_chart_y(p, high), high, false, room);
            if (low < 0) put(ui, c, p, placed, x, vv_chart_y(p, low), low, true, room);
        }
    }
}

static void point(Vivid *ui, const VvChart *c, const VvPlot *p, Placed *placed, const VvVertex *v,
                  size_t i, size_t count) {
    const bool below = (i && v[i - 1].value > v[i].value && (i + 1 == count || v[i + 1].value > v[i].value))
        || (!i && count > 1 && v[1].value > v[0].value);
    const float y = vv_chart_y(p, v[i].value) + (below ? 6 : -6);
    put(ui, c, p, placed, vv_chart_x(c, p, v[i].at), y, v[i].value,
        below && y + 18 < p->rect.y + p->rect.h, INFINITY);
}

void vv_chart_labels(Vivid *ui, const VvChart *c, const VvPlot *p) {
    Placed *placed = vv_alloc(&ui->arena, sizeof(*placed));
    if (!placed) return;
    placed->count = 0;
    if (c->form == VV_BARS) { bars(ui, c, p, placed); return; }
    for (size_t k = 0; k < c->series_count; ++k) {
        const VvSeries *s = &c->series[k];
        if (c->form == VV_LINES)
            for (size_t i = 0; i < s->length; ++i) point(ui, c, p, placed, s->line, i, s->length);
        else if (k + 1 == c->series_count)
            for (size_t i = 0; i < c->pick_count; ++i)
                put(ui, c, p, placed, vv_chart_x(c, p, c->picks[i]), vv_chart_y(p, s->high[i]) - 4,
                    s->high[i], false, INFINITY);
    }
}
