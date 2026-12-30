#include "chart.h"

VividRect vv_chart_bar(const Vivid *ui, const VvChart *c, const VvPlot *p, size_t pick, size_t group) {
    const float pixel = 1 / fmaxf(1, vivid_scale(ui)), pitch = p->rect.w / (float)c->pick_count;
    const float groups = c->stacked ? 1 : (float)c->series_count,
        inner = fmaxf(pixel, pitch * (1 - c->space));
    const float apart = inner / groups >= 5 ? 2 : inner / groups >= 3 * pixel ? pixel : 0;
    const float wide = fmaxf(pixel, fminf(c->thickness, (inner - apart * (groups - 1)) / groups));
    const float all = wide * groups + apart * (groups - 1),
        left = p->rect.x + pitch * ((float)pick + 0.5f) - all / 2;
    const float from = vv_chart_snap(ui, left + (float)group * (wide + apart));
    return (VividRect){from, p->rect.y, fmaxf(pixel, vv_chart_snap(ui, wide)), p->rect.h};
}

static bool covered(const VvChart *c, size_t k, size_t i, bool up) {
    for (size_t next = k + 1; c->stacked && next < c->series_count; ++next)
        if (up ? c->series[next].high[i] > c->series[k].high[i] :
                c->series[next].low[i] < c->series[k].low[i]) return true;
    return false;
}

void vv_chart_bars(Vivid *ui, const VvChart *c, const VvPlot *p) {
    const float pixel = 1 / fmaxf(1, vivid_scale(ui)), zero = vv_chart_snap(ui, vv_chart_y(p, 0));
    for (size_t k = 0; k < c->series_count; ++k) {
        const VvSeries *s = &c->series[k];
        for (size_t i = 0; i < c->pick_count; ++i) {
            if (s->high[i] <= s->low[i]) continue;
            const bool up = s->high[i] > 0, first = up ? s->low[i] <= 0 : s->high[i] >= 0,
                last = !covered(c, k, i, up);
            VividRect r = vv_chart_bar(ui, c, p, i, c->stacked ? 0 : k);
            float top = vv_chart_snap(ui, vv_chart_y(p, s->high[i])),
                bottom = vv_chart_snap(ui, vv_chart_y(p, s->low[i]));
            const float apart = !first && r.w >= 5 && bottom - top > 4 ? 2 : 0;
            if (up) { bottom -= apart; top = fminf(top, bottom - pixel); }
            else { top += apart; bottom = fmaxf(bottom, top + pixel); }
            if (first && up) bottom = zero; else if (first) top = zero;
            r.y = top;
            r.h = bottom - top;
            const float round = last ? fminf(fminf(4, r.w / 2.5f), r.h) : 0;
            const VividCorners corners = up ? (VividCorners){round, round, 0,
                0} : (VividCorners){0, 0, round, round};
            vivid_draw_quad(ui, (VividQuad){.rect = r, .fill = c->colors ? c->colors[i] : s->color,
                .corners = corners});
        }
    }
}

void vv_chart_marker(Vivid *ui, VividPoint at, float radius, VividColor color, VividColor surface) {
    if (surface.a > 0) vivid_draw_circle(ui, at, radius + 2, surface);
    vivid_draw_circle(ui, at, radius, color);
}

void vv_chart_fill(Vivid *ui, const VividPoint *top, const VividPoint *bottom,
                   size_t count, VividColor color) {
    const float scale = fmaxf(1, vivid_scale(ui)), pixel = 1 / scale;
    if (count < 2) return;
    size_t at = 0;
    for (float x = roundf(top[0].x * scale); x < roundf(top[count - 1].x * scale); ++x) {
        const float middle = (x + 0.5f) * pixel;
        while (at + 2 < count && top[at + 1].x < middle) at++;
        const float span = top[at + 1].x - top[at].x;
        const float part = span > 0 ? vv_clamp((middle - top[at].x) / span, 0, 1) : 0;
        const float y = top[at].y + (top[at + 1].y - top[at].y) * part,
            end = bottom[at].y + (bottom[at + 1].y - bottom[at].y) * part;
        if (end != y)
            vivid_draw_rect(ui, (VividRect){x * pixel, fminf(y, end), pixel, fabsf(end - y)}, color, 0);
    }
}

static void line(Vivid *ui, const VvChart *c, const VvPlot *p, const VvSeries *s, bool fill) {
    const float base = vv_chart_y(p, fmax(p->scale.low, fmin(0, p->scale.high)));
    VividPoint *top = vv_alloc(&ui->arena, (s->length + 1) * 2 * sizeof(*top));
    if (!top) return;
    VividPoint *bottom = top + s->length + 1;
    for (size_t i = 0; i < s->length; ++i) {
        top[i] = (VividPoint){vv_chart_x(c, p, s->line[i].at), vv_chart_y(p, s->line[i].value)};
        bottom[i] = (VividPoint){top[i].x, base};
    }
    for (size_t from = 0, to; from < s->length; from = to) {
        for (to = from + 1; to < s->length && !s->line[to].gap; ) to++;
        if (fill)
            vv_chart_fill(ui, top + from, bottom + from, to - from,
                vivid_alpha(s->color, s->color.a * c->fill));
        else if (to - from > 1) vivid_draw_polyline(ui, top + from, to - from, c->stroke, s->color);
        else vivid_draw_circle(ui, top[from], fmaxf(2.5f, c->stroke), s->color);
    }
    if (!fill && c->dots && (float)s->length <= p->rect.w / 10)
        for (size_t i = 0; i < s->length; ++i) vv_chart_marker(ui, top[i], 4, s->color, c->surface);
}

void vv_chart_lines(Vivid *ui, const VvChart *c, const VvPlot *p) {
    for (size_t k = 0; c->fill > 0 && k < c->series_count; ++k) line(ui, c, p, &c->series[k], true);
    for (size_t k = 0; k < c->series_count; ++k) line(ui, c, p, &c->series[k], false);
}

void vv_chart_bands(Vivid *ui, const VvChart *c, const VvPlot *p) {
    const size_t n = c->pick_count;
    VividPoint *top = vv_alloc(&ui->arena, n * 2 * sizeof(*top));
    if (!top) return;
    for (size_t k = 0; k < c->series_count; ++k) {
        const VvSeries *s = &c->series[k];
        for (size_t i = 0; i < n; ++i) {
            top[i] = (VividPoint){vv_chart_x(c, p, c->picks[i]), vv_chart_y(p, s->high[i])};
            top[n + i] = (VividPoint){top[i].x, vv_chart_y(p, s->low[i])};
        }
        vv_chart_fill(ui, top, top + n, n, vivid_alpha(s->color, s->color.a * c->fill));
        if (n > 1) vivid_draw_polyline(ui, top, n, c->stroke, s->color);
        else vivid_draw_circle(ui, top[0], 3, s->color);
    }
}

void vv_chart_behind(Vivid *ui, const VvChart *c, const VvPlot *p) {
    if (!c->spot->on || c->form != VV_BARS) return;
    const float pitch = p->rect.w / (float)c->pick_count, wide = fmaxf(pitch, 6);
    const float x = vv_chart_x(c, p, (size_t)c->spot->at);
    vivid_draw_rect(ui, (VividRect){x - wide / 2, p->rect.y, wide, p->rect.h}, c->hover, fminf(4, wide / 4));
}

void vv_chart_cursor(Vivid *ui, const VvChart *c, const VvPlot *p) {
    if (!c->spot->on || c->form == VV_BARS || !c->read) return;
    const float x = vv_chart_x(c, p, (size_t)c->spot->at);
    double sum = 0;
    vivid_draw_rect(ui, (VividRect){vv_chart_snap(ui, x - 0.5f), p->rect.y, 1, p->rect.h}, c->dimmed, 0);
    for (size_t k = 0; k < c->series_count; ++k) {
        if (!isfinite(c->read[k])) continue;
        const double value = c->form == VV_BANDS ? (sum += fmax(0, vv_chart_safe(c->read[k]))) : c->read[k];
        vv_chart_marker(ui, (VividPoint){x, vv_chart_y(p, value)}, 4, c->series[k].color, c->surface);
    }
}
