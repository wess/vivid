#include "chart.h"

VvChartSource vv_chart_source(const VividSeries *series, size_t count, const char *const *categories,
                              size_t category_count) {
    if (!series) count = 0;
    return (VvChartSource){.series = series, .series_count = count > VV_CHART_SERIES ? VV_CHART_SERIES :
        count, .categories = categories, .category_count = category_count};
}

double vv_chart_value(const VividSeries *s, size_t i) {
    if (i >= s->count) return NAN;
    if (s->at) return s->at(i, s->context);
    return s->values ? s->values[i] : NAN;
}

static double value_of(const void *source, size_t i) { return vv_chart_value(source, i); }

const char *vv_chart_name(Vivid *ui, const VvChartSource *s, size_t i) {
    const char *name = s->categories && i < s->category_count ? s->categories[i] : NULL;
    return name ? vivid_copy(ui, name, strlen(name) + 1) : NULL;
}

float vv_chart_room(const Vivid *ui, VividKey key) {
    VividRect r;
    const float width = vivid_rect(ui, key, &r) && r.w > 0 ? r.w : ui->width;
    return vv_clamp(width, 32, 4096);
}

static void widen(VvChart *c, double v) {
    if (v < c->low) c->low = v;
    if (v > c->high) c->high = v;
}

static void stack(VvChart *c, const VvChartSource *s, size_t i, double *low, double *high) {
    *low = *high = 0;
    for (size_t k = 0; k < s->series_count; ++k) {
        const double raw = vv_chart_value(&s->series[k], i), v = isfinite(raw) ? vv_chart_safe(raw) : 0;
        c->any |= isfinite(raw);
        if (v > 0) *high = c->stacked ? *high + v : fmax(*high, v);
        else if (c->form == VV_BARS) *low = c->stacked ? *low + v : fmin(*low, v);
    }
}

static bool pick(Vivid *ui, VvChart *c, const VvChartSource *s, size_t columns) {
    const size_t each = c->form == VV_BANDS ? 2 : 1, groups = c->count <= columns ? c->count : columns / each;
    c->picks = vv_alloc(&ui->arena, groups * each * sizeof(*c->picks));
    if (!c->picks) return false;
    const size_t size = c->count / groups, more = c->count % groups;
    for (size_t g = 0, i = 0; g < groups; ++g) {
        const size_t end = i + size + (g < more);
        size_t tall = i, small = i;
        double most = -1, least = INFINITY;
        for (; i < end; ++i) {
            double low, high;
            stack(c, s, i, &low, &high);
            widen(c, low);
            widen(c, high);
            const double reach = fmax(high, -low);
            if (reach > most) { most = reach; tall = i; }
            if (reach < least) { least = reach; small = i; }
        }
        if (each == 1 || tall == small) c->picks[c->pick_count++] = tall;
        else {
            c->picks[c->pick_count++] = tall < small ? tall : small;
            c->picks[c->pick_count++] = tall < small ? small : tall;
        }
    }
    return true;
}

static bool ends(Vivid *ui, VvChart *c, const VvChartSource *s) {
    const size_t bytes = c->pick_count * sizeof(double);
    double *up = vv_alloc(&ui->arena, bytes), *down = vv_alloc(&ui->arena, bytes);
    if (!up || !down) return false;
    memset(up, 0, bytes);
    memset(down, 0, bytes);
    for (size_t k = 0; k < c->series_count; ++k) {
        VvSeries *to = &c->series[k];
        to->low = vv_alloc(&ui->arena, bytes);
        to->high = vv_alloc(&ui->arena, bytes);
        if (!to->low || !to->high) return false;
        for (size_t p = 0; p < c->pick_count; ++p) {
            const double raw = vv_chart_value(&s->series[k], c->picks[p]);
            double v = isfinite(raw) ? vv_chart_safe(raw) : 0;
            if (c->form == VV_BANDS) v = fmax(0, v);
            double *from = v < 0 ? down : up;
            if (!c->stacked) from[p] = 0;
            to->low[p] = fmin(from[p], from[p] + v);
            to->high[p] = fmax(from[p], from[p] + v);
            from[p] += v;
        }
    }
    return true;
}

static bool lines(Vivid *ui, VvChart *c, const VvChartSource *s, size_t columns) {
    for (size_t k = 0; k < c->series_count; ++k) {
        VvSeries *to = &c->series[k];
        to->line = vv_chart_thin(ui, value_of, &s->series[k], s->series[k].count, columns, &to->length);
        if (!to->line && s->series[k].count) return false;
        c->any |= to->length > 0;
        for (size_t i = 0; i < to->length; ++i) widen(c, to->line[i].value);
    }
    return true;
}

bool vv_chart_load(Vivid *ui, VvChart *c, const VvChartSource *s, float width) {
    const VividTheme *t = vivid_theme(ui);
    const size_t columns = (size_t)vv_clamp(width * fmaxf(1, vivid_scale(ui)), 32, 4096);
    c->series_count = s->series_count;
    c->series = vv_alloc(&ui->arena, (s->series_count + 1) * sizeof(*c->series));
    if (!c->series) return false;
    for (size_t k = 0; k < s->series_count; ++k) {
        const VividSeries *from = &s->series[k];
        const bool primary = s->series_count == 1 && vv_unset(from->color);
        c->series[k] = (VvSeries){.color = primary ? t->primary : vv_chart_color(t, from->color, k),
            .name = from->name ? vivid_copy(ui, from->name, strlen(from->name) + 1) : NULL};
        if (from->count > c->count) c->count = from->count;
    }
    c->room = width;
    c->low = c->form == VV_LINES && !c->zero ? INFINITY : 0;
    c->high = c->form == VV_LINES && !c->zero ? -INFINITY : 0;
    if (!c->count) return true;
    if (c->form == VV_LINES ? !lines(ui, c, s, columns)
                            : !pick(ui, c, s, c->form == VV_BARS ? (size_t)(width / 3) : (size_t)width) ||
                                !ends(ui, c, s)) return false;
    const size_t named = s->categories ? s->category_count < c->count ? s->category_count : c->count : 0;
    c->name_step = 1 + (c->count - 1) / (size_t)fmaxf(1, width / 10);
    c->names = named ? vv_alloc(&ui->arena, (1 + (named - 1) / c->name_step) * sizeof(*c->names)) : NULL;
    for (size_t i = 0; c->names && i < named; i += c->name_step)
        c->names[c->name_count++] = vv_chart_name(ui, s, i);
    return true;
}
