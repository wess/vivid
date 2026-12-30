#include "chart.h"

static void paint(Vivid *ui, VividRect r, void *context) {
    const VvChart *c = context;
    const VvPlot p = vv_chart_plot(ui, c, r);
    const bool late = vv_resized(ui, c->wire.key, (VividSize){c->room, r.h},
        (VividRect){.w = vv_clamp(r.w, 32, 4096), .h = r.h});
    if (late && (c->spot->on || c->count > (size_t)(c->room / 3))) vivid_animate(ui);
    vv_chart_behind(ui, c, &p);
    vv_chart_ticks(ui, c, &p);
    if (c->form == VV_BARS) vv_chart_bars(ui, c, &p);
    else if (c->form == VV_LINES) vv_chart_lines(ui, c, &p);
    else vv_chart_bands(ui, c, &p);
    vv_chart_cursor(ui, c, &p);
    if (c->values) vv_chart_labels(ui, c, &p);
    vv_chart_names(ui, c, &p, r);
}

static bool go(VvChart *c, int64_t to, bool keyed) {
    const int64_t last = (int64_t)c->count - 1;
    to = to < 0 ? 0 : to > last ? last : to;
    const bool same = c->spot->on && c->spot->at == to;
    *c->spot = (VvChartSpot){.at = to, .on = true, .keyed = keyed};
    return !same || keyed;
}

static bool leave(VvChart *c) {
    const bool was = c->spot->on;
    c->spot->on = false;
    return was;
}

static bool keys(VvChart *c, const VividEvent *e) {
    const bool on = c->spot->on;
    const int64_t at = c->spot->at, last = (int64_t)c->count - 1, page = last / 10 + 1;
    const int64_t pick = (int64_t)(c->form == VV_LINES ? 0 : vv_chart_pick(c, (size_t)(at < 0 ? 0 : at))),
        picks = (int64_t)c->pick_count;
    const bool every = c->form == VV_LINES || c->pick_count == c->count;
    const int64_t step = every ? 1 + last / (int64_t)c->room : 0;
    if (e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER)) return false;
    switch (e->keyboard) {
        case VV_LEFT:
            return go(c, !on ? last : every ? at - step : (int64_t)c->picks[pick ? pick - 1 : 0], true);
        case VV_RIGHT:
            return go(c, !on ? 0 : every ? at + step : (int64_t)c->picks[pick + 1 < picks ? pick + 1 : pick],
                true);
        case VV_PAGE_UP: return go(c, on ? at - page : last, true);
        case VV_PAGE_DOWN: return go(c, on ? at + page : 0, true);
        case VV_HOME: return go(c, 0, true);
        case VV_END: return go(c, last, true);
        case VV_ESCAPE: return leave(c);
        default: return false;
    }
}

static bool event(Vivid *ui, const VividEvent *e, void *context) {
    VvChart *c = context;
    VividRect r;
    if (!vivid_rect(ui, c->wire.key, &r)) return false;
    switch (e->kind) {
        case VV_POINTER_MOVE: case VV_DRAG: {
            const VvPlot p = vv_chart_plot(ui, c, r);
            if (e->x < p.rect.x - 4 || e->x > p.rect.x + p.rect.w + 4) return leave(c);
            return go(c, (int64_t)vv_chart_at(c, &p, e->x), false);
        }
        case VV_HOVER: return e->value <= 0 && !c->spot->keyed && leave(c);
        case VV_FOCUS: return e->value <= 0 && leave(c);
        case VV_KEY_DOWN:
            if (e->keyboard != VV_ENTER && e->keyboard != VV_SPACE) return keys(c, e);
            break;
        case VV_PRESS: break;
        default: return false;
    }
    if (!c->spot->on) return false;
    VvWire wire = c->wire;
    wire.index = c->spot->at;
    const size_t name = (size_t)c->spot->at / c->name_step;
    vv_send(ui, &wire, (VividEvent){.kind = VV_PRESS, .value = 1,
            .text = (size_t)c->spot->at % c->name_step == 0 && name < c->name_count ? c->names[name] : NULL});
    return true;
}

static const char *title(Vivid *ui, const VvChartSource *s, size_t i) {
    const char *name = vv_chart_name(ui, s, i);
    return name ? name : s->categories ? "" : vivid_format(ui, "%zu", i + 1);
}

enum { ROWS = VV_CHART_SERIES + 1 };
static size_t reading(Vivid *ui, const VvChart *c, const VvChartSource *s, size_t at, VvEntryRow rows[ROWS]) {
    size_t count = 0;
    double sum = 0;
    for (size_t k = 0; k < c->series_count; ++k) {
        const double v = vv_chart_value(&s->series[k], at);
        if (!isfinite(v)) continue;
        rows[count++] = (VvEntryRow){.name = c->series[k].name,
            .value = vivid_chart_value(ui, v, c->prefix, c->suffix),
            .color = c->series_count > 1 ? c->series[k].color : (VividColor){0}};
        sum += vv_chart_safe(v);
    }
    if (c->stacked && count > 1)
        rows[count++] = (VvEntryRow){.name = "Total",
            .value = vivid_chart_value(ui, sum, c->prefix, c->suffix)};
    return count;
}

static const char *sentence(Vivid *ui, const char *head, const VvEntryRow *rows, size_t count) {
    const char *text = head;
    for (size_t i = 0; i < count && text; ++i)
        text = vivid_format(ui, "%s%s%s%s%s", text, i ? ", " : *text ? ": " : "",
            rows[i].name ? rows[i].name : "", rows[i].name ? " " : "", rows[i].value);
    return text ? text : "";
}

static void tip(Vivid *ui, VividId canvas, const VvChart *c, const VvChartSource *s) {
    VvEntryRow rows[ROWS];
    VividRect r;
    const size_t at = (size_t)c->spot->at, count = reading(ui, c, s, at, rows);
    if (!count || !vivid_rect(ui, c->wire.key, &r)) return;
    const VvPlot p = vv_chart_plot(ui, c, (VividRect){0, 0, r.w, r.h});
    const float half = c->form == VV_BARS ? fminf(p.rect.w / (float)c->pick_count, 80) / 2 : 2;
    vv_chart_tip(ui, canvas, c->wire.key, (VividRect){vv_chart_x(c, &p, at) - half, p.rect.y, 2 * half,
        p.rect.h}, VV_AFTER, title(ui, s, at), rows, count);
}

static void notes(Vivid *ui, VividId canvas, const VvChart *c, const VvChartSource *s) {
    VvEntryRow rows[ROWS];
    if (c->count > VV_NOTES) {
        vv_chart_note(ui, canvas, VV_LIST_ITEM,
            vivid_format(ui, "%s positions, from %s to %s",
            vivid_chart_value(ui, (double)c->count, NULL, NULL),
            vivid_chart_value(ui, c->low, c->prefix, c->suffix),
            vivid_chart_value(ui, c->high, c->prefix, c->suffix)));
        return;
    }
    for (size_t i = 0; i < c->count; ++i) {
        const size_t count = reading(ui, c, s, i, rows);
        vv_chart_note(ui, canvas, VV_LIST_ITEM, count ? sentence(ui, title(ui, s, i), rows, count) :
            vivid_format(ui, "%s: none", title(ui, s, i)));
    }
}

static const VividColor *bar_colors(Vivid *ui, const VvChart *c, const VvPlan *p) {
    if ((!p->varied && !(p->colors && p->color_count)) || c->series_count != 1 || c->form != VV_BARS)
        return NULL;
    VividColor *all = vv_alloc(&ui->arena, (c->pick_count + 1) * sizeof(*all));
    for (size_t i = 0; all && i < c->pick_count; ++i)
        all[i] = vv_chart_color(vivid_theme(ui), p->colors &&
            p->color_count ? p->colors[c->picks[i] % p->color_count] : (VividColor){0}, c->picks[i]);
    return all;
}

VividId vv_chart_make(Vivid *ui, VividId parent, VividNode box, VvChart made, VvPlan p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = made.wire.key;
    if (!p.series && (p.single.values || p.single.count)) { p.series = &p.single; p.series_count = 1; }
    VvChartSource s = vv_chart_source(p.series, p.series_count, p.categories, p.category_count);
    VividSeries only[1];
    if (s.series_count == 1 && vv_unset(s.series[0].color)) {
        only[0] = s.series[0];
        only[0].color = p.single.color;
        s.series = only;
    }
    for (size_t k = 0; k < s.series_count && !p.category_count; ++k)
        if (s.series[k].count > s.category_count) s.category_count = s.series[k].count;
    VvChartSpot *spot = vivid_state(ui, vivid_subkey(key, "spot"), sizeof(VvChartSpot), NULL);
    made.prefix = p.prefix ? vivid_format(ui, "%s", p.prefix) : NULL;
    made.suffix = p.suffix ? vivid_format(ui, "%s", p.suffix) : NULL;
    made.font = vv_face(t);
    made.axis = !p.no_axis;
    made.grid = !p.no_grid;
    made.values = p.values;
    made.text = t->text;
    made.dimmed = t->dimmed;
    made.lines = t->border;
    made.surface = t->surface;
    made.hover = vivid_alpha(t->text, t->dark ? 0.08f : 0.05f);
    made.spot = spot;
    if (!spot || !vv_chart_load(ui, &made, &s, vv_chart_room(ui, key))) return VV_NONE;
    made.colors = bar_colors(ui, &made, &p);
    if (p.no_hover || made.wire.disabled || !made.any) spot->on = false;
    if (spot->at >= (int64_t)made.count) spot->at = made.count ? (int64_t)made.count - 1 : 0;
    double *read = vv_alloc(&ui->arena, (made.series_count + 1) * sizeof(*read));
    VvEntryRow *rows = vv_alloc(&ui->arena, (made.series_count + 1) * sizeof(*rows));
    if (!read || !rows) return VV_NONE;
    bool named = false;
    for (size_t k = 0; k < made.series_count; ++k) {
        read[k] = vv_chart_value(&s.series[k], (size_t)spot->at);
        rows[k] = (VvEntryRow){.name = made.series[k].name, .color = made.series[k].color};
        named |= made.series[k].name != NULL;
    }
    made.read = read;
    VvChart *c = vivid_copy(ui, &made, sizeof(made));
    if (!c) return VV_NONE;
    const VividId canvas = vv_chart_stage(ui, parent, &c->wire, (VvStage){.label = p.label, .empty = p.empty,
        .any = made.any, .legend = named && made.series_count > 1 && !p.no_legend, .hover = !p.no_hover,
        .box = box, .height = 220}, rows, made.series_count, paint, event, c);
    if (!made.any) return VV_NONE;
    notes(ui, canvas, c, &s);
    if (spot->on) tip(ui, canvas, c, &s);
    return VV_NONE;
}
