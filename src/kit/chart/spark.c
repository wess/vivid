#include "chart.h"

typedef struct { VvVertex *line; size_t length, count; double low, high; float stroke; bool fill, last;
    VividColor color, surface; } Spark;
typedef struct { const double *data; } Raw;

static double value_of(const void *source, size_t i) { return ((const Raw *)source)->data[i]; }

static void paint(Vivid *ui, VividRect r, void *context) {
    const Spark *s = context;
    const float edge = s->last ? fmaxf(s->stroke, 5) : s->stroke / 2 + 0.5f;
    const VividRect in = {r.x + edge, r.y + edge, fmaxf(1, r.w - 2 * edge), fmaxf(1, r.h - 2 * edge)};
    VividPoint *top = vv_alloc(&ui->arena, s->length * 2 * sizeof(*top));
    if (!top) return;
    const double span = s->high - s->low;
    for (size_t i = 0; i < s->length; ++i) {
        const double up = span > 0 ? (s->line[i].value - s->low) / span : 0.5;
        const double along = s->count > 1 ? (double)s->line[i].at / (double)(s->count - 1) : 0.5;
        top[i] = (VividPoint){in.x + in.w * (float)along, in.y + in.h * (float)(1 - up)};
        top[s->length + i] = (VividPoint){top[i].x, r.y + r.h};
    }
    for (size_t from = 0, to; from < s->length; from = to) {
        for (to = from + 1; to < s->length && !s->line[to].gap; ) to++;
        if (s->fill)
            vv_chart_fill(ui, top + from, top + s->length + from, to - from,
                vivid_alpha(s->color, s->color.a * 0.15f));
        if (to - from > 1) vivid_draw_polyline(ui, top + from, to - from, s->stroke, s->color);
        else vivid_draw_circle(ui, top[from], fmaxf(2, s->stroke), s->color);
    }
    if (s->last) vv_chart_marker(ui, top[s->length - 1], 3, s->color, s->surface);
}

VividId vivid_sparkline(Vivid *ui, VividId parent, VividSparkline p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "Trend");
    const float width = p.width > 0 ? p.width : 120;
    const Raw raw = {p.data};
    Spark s = {.count = p.data ? p.count : 0, .low = INFINITY, .high = -INFINITY,
        .stroke = p.stroke > 0 ? p.stroke : 2, .fill = p.fill, .last = p.last,
        .color = vv_unset(p.color) ? t->primary : vv_chart_color(t, p.color, 0), .surface = t->surface};
    s.line = vv_chart_thin(ui, value_of, &raw, s.count, (size_t)vv_clamp(width * fmaxf(1, vivid_scale(ui)),
        32, 4096), &s.length);
    for (size_t i = 0; i < s.length; ++i) {
        s.low = fmin(s.low, s.line[i].value);
        s.high = fmax(s.high, s.line[i].value);
    }
    VividNode n = {.role = VV_IMAGE, .id = key, .width = 120, .height = 32, .rigid = true};
    const char *name = p.label ? p.label : "Trend";
    n.label = !s.length ? vivid_format(ui, "%s: no data", name) : vivid_format(ui,
        "%s: last %s, lowest %s, highest %s", name, vivid_chart_value(ui, s.line[s.length - 1].value, NULL,
        NULL), vivid_chart_value(ui, s.low, NULL, NULL), vivid_chart_value(ui, s.high, NULL, NULL));
    if (s.length) { n.paint = paint; n.paint_context = vivid_copy(ui, &s, sizeof(s)); }
    VV_PLACE(n, p);
    if (s.length && !n.paint_context) return VV_NONE;
    return vivid_node(ui, parent, n);
}
