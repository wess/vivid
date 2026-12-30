#include "chart.h"

double vv_chart_safe(double v) {
    const double most = 1e300, least = 1e-290;
    return isnan(v) || fabs(v) < least ? 0 : v > most ? most : v < -most ? -most : v;
}

VividChartAxis vivid_chart_axis(double low, double high, int target) {
    low = vv_chart_safe(low);
    high = vv_chart_safe(high);
    if (high < low) { const double swap = low; low = high; high = swap; }
    const double least = fmax(fabs(low), fabs(high)) * 1e-9;
    if (high - low <= least) {
        const double pad = low == 0 && high == 0 ? 1 : fabs(high) / 2;
        if (low > 0) low = fmax(0, low - pad); else low -= pad;
        if (high < 0) high = fmin(0, high + pad); else high += pad;
    }
    if (target < 2) target = 2;
    if (target > VV_CHART_TICKS - 2) target = VV_CHART_TICKS - 2;
    const double raw = (high - low) / (target - 1), unit = pow(10, floor(log10(raw))), lead = raw / unit;
    static const double nice[] = {1, 2, 5, 10, 20};
    int at = lead < 1.5 ? 0 : lead < 3 ? 1 : lead < 7 ? 2 : 3;
    VividChartAxis s;
    do {
        s = (VividChartAxis){.step = nice[at] * unit};
        s.low = floor(low / s.step + 1e-9) * s.step;
        s.count = (int)fmin(VV_CHART_TICKS + 1, fmax(1, ceil((high - s.low) / s.step - 1e-9))) + 1;
    } while (s.count > VV_CHART_TICKS && ++at < 5);
    s.high = s.low + s.step * (s.count - 1);
    return s;
}

double vivid_chart_tick(const VividChartAxis *s, int i) {
    if (!s) return 0;
    const double at = s->low + s->step * i;
    return fabs(at) < s->step * 1e-6 ? 0 : at;
}

static const char *words(Vivid *ui, double value, VvFigure style) {
    const size_t room = 64 + (style.prefix ? strlen(style.prefix) : 0) +
        (style.suffix ? strlen(style.suffix) : 0);
    char text[96], *out = room <= sizeof(text) ? text : vv_alloc(&ui->arena, room);
    return out ? vivid_format(ui, "%s", vv_figure(out, room, value, style)) : "";
}

const char *vivid_chart_label(Vivid *ui, const VividChartAxis *s, double value,
                              const char *prefix, const char *suffix) {
    if (!s) return vivid_chart_value(ui, value, prefix, suffix);
    static const struct { double unit; const char *mark; } units[] = {{1e12, "T"}, {1e9, "B"},
        {1e6, "M"}, {1e3, "k"}};
    const double most = fmax(fabs(s->low), fabs(s->high));
    for (size_t i = 0; i < 4 && most >= 1e4 && most < 1e15; ++i) {
        if (most < units[i].unit) continue;
        if (value == 0) break;
        const char *tail = suffix ? vivid_format(ui, "%s%s", units[i].mark, suffix) : units[i].mark;
        return words(ui, value / units[i].unit,
            (VvFigure){.decimals = vv_figure_places(s->step / units[i].unit), .trim = true,
            .prefix = prefix, .suffix = tail});
    }
    return words(ui, value, (VvFigure){.decimals = vv_figure_places(s->step), .group = true,
        .trim = s->step < 1e-9, .prefix = prefix, .suffix = suffix});
}

const char *vivid_chart_value(Vivid *ui, double value, const char *prefix, const char *suffix) {
    const double size = fabs(value);
    const bool small = size > 0 && size < 1;
    const unsigned places = small ? (unsigned)fmin(9, 2 - floor(log10(size))) : 2;
    return words(ui, value, (VvFigure){.decimals = places, .trim = true, .group = true,
        .prefix = prefix, .suffix = suffix});
}

VividColor vv_chart_color(const VividTheme *t, VividColor set, size_t i) {
    static const uint8_t order[] = {VV_HUE_BLUE, VV_HUE_TEAL, VV_HUE_GRAPE, VV_HUE_ORANGE, VV_HUE_GREEN,
        VV_HUE_RED, VV_HUE_INDIGO, VV_HUE_YELLOW, VV_HUE_CYAN, VV_HUE_PINK, VV_HUE_LIME, VV_HUE_VIOLET};
    const int shade = t->dark ? 4 : 6;
    if (vv_unset(set)) return t->palette[order[i % sizeof(order)]][shade];
    if (set.a < 0 && set.r >= 0 && set.r < VV_HUES) return t->palette[(unsigned)set.r][shade];
    return set.a < 0 ? vv_solid(t, set) : set;
}
