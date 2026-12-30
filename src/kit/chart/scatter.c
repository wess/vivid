#include "chart.h"

typedef struct { VividDot at; int64_t index; unsigned series; } Mark;
typedef struct {
    VvChart axes;
    Mark *marks;
    size_t count, total;
    double left, right;
    float marker;
    const char *x_prefix, *x_suffix, *x_label, *y_label;
    VividChartAxis across;
} Scatter;

static bool drawable(VividDot d) { return isfinite(d.x) && isfinite(d.y); }

static float across(const Scatter *s, const VvPlot *p, double x) {
    return p->rect.x + p->rect.w *
        (float)((vv_chart_safe(x) - s->across.low) / (s->across.high - s->across.low));
}

static VividPoint place(const Scatter *s, const VvPlot *p, const Mark *m) {
    return (VividPoint){across(s, p, m->at.x), vv_chart_y(p, m->at.y)};
}

static VvPlot plot(Vivid *ui, const Scatter *s, VividRect r) {
    const float above = s->y_label ? 20 : 0, below = (s->axes.axis ? 22 : 0) + (s->x_label ? 18 : 0);
    r.y += above;
    r.h = fmaxf(1, r.h - above - below);
    return vv_chart_plot(ui, &s->axes, r);
}

static void paint(Vivid *ui, VividRect r, void *context) {
    const Scatter *s = context;
    const VvChart *c = &s->axes;
    const VvPlot p = plot(ui, s, r);
    float before = -INFINITY;
    if (s->y_label) {
        const VividText text = vv_chart_text(c, s->y_label);
        vivid_draw_text(ui, (VividPoint){r.x, r.y}, &text, 0, c->dimmed);
    }
    if (s->x_label) {
        VividText text = vv_chart_text(c, s->x_label);
        text.align = VV_TEXT_CENTER;
        vivid_draw_text(ui, (VividPoint){p.rect.x, r.y + r.h - 15}, &text, p.rect.w, c->dimmed);
    }
    for (int i = 0; i < s->across.count; ++i) {
        const double value = vivid_chart_tick(&s->across, i);
        const float x = vv_chart_snap(ui, across(s, &p, value) - 0.5f);
        if (c->grid) vivid_draw_rect(ui, (VividRect){x, p.rect.y, 1, p.rect.h}, c->lines, 0);
        if (!c->axis) continue;
        const VividText text = vv_chart_text(c, vivid_chart_label(ui, &s->across, value,
            s->x_prefix, s->x_suffix));
        const float w = vivid_measure(ui, &text, 0).w,
            at = vv_clamp(x - w / 2, r.x, fmaxf(r.x, r.x + r.w - w));
        if (at < before + 8) continue;
        before = at + w;
        vivid_draw_text(ui, (VividPoint){at, p.rect.y + p.rect.h + 7}, &text, 0, c->dimmed);
    }
    vv_chart_ticks(ui, c, &p);
    const VividColor ring = s->count <= 400 ? c->surface : (VividColor){0};
    for (size_t i = 0; i < s->count; ++i)
        vv_chart_marker(ui, place(s, &p, &s->marks[i]), s->marker / 2,
            vivid_alpha(c->series[s->marks[i].series].color, s->count > 400 ? 0.7f : 1), ring);
    if (c->spot->on && (size_t)c->spot->at < s->count) {
        const Mark *m = &s->marks[c->spot->at];
        vv_chart_marker(ui, place(s, &p, m), s->marker / 2 + 2, c->series[m->series].color, c->surface);
    }
}

static int64_t nearest(const Scatter *s, const VvPlot *p, float x, float y) {
    float best = 24 * 24;
    int64_t found = -1;
    for (size_t i = 0; i < s->count; ++i) {
        const VividPoint at = place(s, p, &s->marks[i]);
        const float away = (at.x - x) * (at.x - x) + (at.y - y) * (at.y - y);
        if (away < best) { best = away; found = (int64_t)i; }
    }
    return found;
}

static bool go(VvChartSpot *spot, int64_t to, bool keyed) {
    const VvChartSpot was = *spot;
    *spot = (VvChartSpot){.at = to < 0 ? was.at : to, .on = to >= 0, .keyed = keyed};
    return was.on != spot->on || was.at != spot->at;
}

static bool event(Vivid *ui, const VividEvent *e, void *context) {
    Scatter *s = context;
    VvChartSpot *spot = s->axes.spot;
    const int64_t n = (int64_t)s->count;
    VividRect r;
    if (!vivid_rect(ui, s->axes.wire.key, &r)) return false;
    switch (e->kind) {
        case VV_POINTER_MOVE:
            case VV_DRAG:
                { const VvPlot p = plot(ui, s, r); return go(spot, nearest(s, &p, e->x, e->y), false); }
        case VV_HOVER: return e->value <= 0 && !spot->keyed && go(spot, -1, false);
        case VV_FOCUS: return e->value <= 0 && go(spot, -1, false);
        case VV_KEY_DOWN:
            if (e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER)) return false;
            if (e->keyboard == VV_RIGHT || e->keyboard == VV_DOWN) {
                go(spot, spot->on ? (spot->at + 1) % n : 0, true);
                return true;
            }
            if (e->keyboard == VV_LEFT || e->keyboard == VV_UP) {
                go(spot, spot->on ? (spot->at + n - 1) % n : n - 1, true);
                return true;
            }
            if (e->keyboard == VV_HOME || e->keyboard == VV_END) {
                go(spot, e->keyboard == VV_HOME ? 0 : n - 1, true);
                return true;
            }
            if (e->keyboard == VV_ESCAPE) return go(spot, -1, false);
            if (e->keyboard != VV_ENTER && e->keyboard != VV_SPACE) return false;
            break;
        case VV_PRESS: break;
        default: return false;
    }
    if (!spot->on || spot->at >= n) return false;
    Mark *m = &s->marks[spot->at];
    VvWire wire = s->axes.wire;
    wire.index = m->index;
    vv_send(ui, &wire, (VividEvent){.kind = VV_PRESS, .value = (float)m->series,
        .text = s->axes.series[m->series].name, .data = &m->at});
    return true;
}

static bool load(Vivid *ui, Scatter *s, const VividDots *series, size_t count, VividSize size) {
    VvChart *c = &s->axes;
    s->left = c->low = INFINITY;
    s->right = c->high = -INFINITY;
    for (size_t k = 0; k < count; ++k)
        for (size_t i = 0; series[k].dots && i < series[k].count; ++i) {
            const VividDot d = {vv_chart_safe(series[k].dots[i].x), vv_chart_safe(series[k].dots[i].y)};
            if (!drawable(series[k].dots[i])) continue;
            s->left = fmin(s->left, d.x);
            s->right = fmax(s->right, d.x);
            c->low = fmin(c->low, d.y);
            c->high = fmax(c->high, d.y);
            s->total++;
        }
    c->any = s->total > 0;
    if (!s->total) return true;
    enum { CROWD = 2000, SIDE = 3 };
    const size_t wide = (size_t)vv_clamp(size.w / SIDE, 8, 1024),
        tall = (size_t)vv_clamp(size.h / SIDE, 8, 512);
    const bool crowd = s->total > CROWD;
    uint8_t *seen = crowd ? vv_alloc(&ui->arena, wide * tall) : NULL;
    s->marks = vv_alloc(&ui->arena,
        (crowd && s->total > wide * tall * count ? wide * tall * count : s->total) * sizeof(*s->marks));
    if (!s->marks || (crowd && !seen)) return false;
    const double span_x = fmax(s->right - s->left, 1e-300), span_y = fmax(c->high - c->low, 1e-300);
    for (size_t k = 0; k < count; ++k) {
        if (seen) memset(seen, 0, wide * tall);
        for (size_t i = 0; series[k].dots && i < series[k].count; ++i) {
            const VividDot d = series[k].dots[i];
            if (!drawable(d)) continue;
            const size_t x = (size_t)fmin((vv_chart_safe(d.x) - s->left) / span_x * (double)wide,
                (double)wide - 1);
            const size_t y = (size_t)fmin((vv_chart_safe(d.y) - c->low) / span_y * (double)tall,
                (double)tall - 1);
            if (seen && seen[y * wide + x]) continue;
            if (seen) seen[y * wide + x] = 1;
            s->marks[s->count++] = (Mark){d, (int64_t)i, (unsigned)k};
        }
    }
    return true;
}

static const char *title(Vivid *ui, const char *text) { return text ? vivid_format(ui, "%s", text) : NULL; }

VividId vivid_scatterchart(Vivid *ui, VividId parent, VividScatterChart p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "Chart");
    const size_t count = !p.series ? 0 : p.series_count > VV_CHART_SERIES ? VV_CHART_SERIES : p.series_count;
    VvChartSpot *spot = vivid_state(ui, vivid_subkey(key, "spot"), sizeof(VvChartSpot), NULL);
    Scatter *s = vv_alloc(&ui->arena, sizeof(*s));
    VvSeries *series = vv_alloc(&ui->arena, (count + 1) * sizeof(*series));
    VvEntryRow *rows = vv_alloc(&ui->arena, (count + 1) * sizeof(*rows));
    if (!spot || !s || !series || !rows) return VV_NONE;
    *s = (Scatter){.marker = p.marker > 0 ? fminf(p.marker, 64) : 8, .x_prefix = title(ui, p.x_prefix),
            .x_suffix = title(ui, p.x_suffix), .x_label = title(ui, p.x_label),
            .y_label = title(ui, p.y_label), .axes = {
        .wire = VV_WIRE(key, p), .form = VV_LINES, .series = series, .series_count = count, .spot = spot,
            .font = vv_face(t), .dots = true, .axis = !p.no_axis, .grid = !p.no_grid, .text = t->text,
            .dimmed = t->dimmed, .lines = t->border, .surface = t->surface, .prefix = title(ui, p.y_prefix),
            .suffix = title(ui, p.y_suffix)}};
    bool named = false;
    for (size_t k = 0; k < count; ++k) {
        const bool primary = count == 1 && vv_unset(p.series[k].color);
        series[k] = (VvSeries){.name = title(ui, p.series[k].name),
            .color = primary ? t->primary : vv_chart_color(t, p.series[k].color, k)};
        rows[k] = (VvEntryRow){.name = series[k].name, .color = series[k].color};
        named |= series[k].name != NULL;
    }
    VividRect r;
    const VividSize size = vivid_rect(ui, key, &r) && r.w > 0 ? (VividSize){r.w,
        r.h} : (VividSize){vv_chart_room(ui, key), 220};
    if (!load(ui, s, p.series, count, size)) return VV_NONE;
    if (s->count) s->across = vivid_chart_axis(s->left, s->right, (int)vv_clamp(size.w / 90 + 1, 3, 8));
    if (p.no_hover || p.disabled || spot->at >= (int64_t)s->count) *spot = (VvChartSpot){0};
    VividNode box = {0};
    VV_PLACE(box, p);
    const VividId canvas = vv_chart_stage(ui, parent, &s->axes.wire, (VvStage){.label = p.label,
        .empty = p.empty, .any = s->axes.any, .legend = named && count > 1 && !p.no_legend,
        .hover = !p.no_hover, .box = box, .height = 240}, rows, count, paint, event, s);
    if (!s->count) return VV_NONE;
    const char *x_name = p.x_label ? p.x_label : "x", *y_name = p.y_label ? p.y_label : "y";
    if (s->total > VV_NOTES)
        vv_chart_note(ui, canvas, VV_LIST_ITEM,
            vivid_format(ui, "%s points, %s from %s to %s, %s from %s to %s",
            vivid_chart_value(ui, (double)s->total, NULL, NULL), x_name,
            vivid_chart_value(ui, s->left, p.x_prefix, p.x_suffix),
            vivid_chart_value(ui, s->right, p.x_prefix, p.x_suffix), y_name,
            vivid_chart_value(ui, s->axes.low, p.y_prefix, p.y_suffix),
            vivid_chart_value(ui, s->axes.high, p.y_prefix, p.y_suffix)));
    for (size_t i = 0; i < s->count && s->total <= VV_NOTES; ++i)
        vv_chart_note(ui, canvas, VV_LIST_ITEM,
            vivid_format(ui, "%s%s%s %s, %s %s",
            series[s->marks[i].series].name ? series[s->marks[i].series].name : "",
            series[s->marks[i].series].name ? ": " : "", x_name,
            vivid_chart_value(ui, s->marks[i].at.x, p.x_prefix, p.x_suffix), y_name,
            vivid_chart_value(ui, s->marks[i].at.y, p.y_prefix, p.y_suffix)));
    if (!spot->on || !vivid_rect(ui, key, &r)) return VV_NONE;
    const Mark *m = &s->marks[spot->at];
    const VvPlot at = plot(ui, s, (VividRect){0, 0, r.w, r.h});
    const VividPoint c = place(s, &at, m);
    const VvEntryRow two[] = {{.name = x_name, .value = vivid_chart_value(ui, m->at.x, p.x_prefix,
        p.x_suffix)}, {.name = y_name, .value = vivid_chart_value(ui, m->at.y, p.y_prefix, p.y_suffix)}};
    vv_chart_tip(ui, canvas, key, (VividRect){c.x - 4, c.y - 4, 8, 8}, VV_ABOVE,
        series[m->series].name, two, 2);
    return VV_NONE;
}
