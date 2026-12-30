#ifndef VV_KIT_CHART_H
#define VV_KIT_CHART_H

#include "../kit.h"
#include "../choice/figure.h"
#include <vivid/kit/chart.h>

/* Zero for values that aren't finite. */
double vv_chart_safe(double value);

VividColor vv_chart_color(const VividTheme *theme, VividColor set, size_t i);

typedef enum { VV_BARS, VV_LINES, VV_BANDS } VvForm;
typedef struct { size_t at; double value; bool gap; } VvVertex;
typedef struct {
    const char *name;
    VividColor color;
    VvVertex *line;
    size_t length;
    double *low, *high;
} VvSeries;

typedef struct { int64_t at, series; bool on, keyed; } VvChartSpot;

typedef struct {
    VvWire wire;
    VvForm form;
    VvSeries *series;
    size_t series_count, count;
    size_t *picks, pick_count;
    const char **names;
    size_t name_count, name_step;
    double low, high;
    bool any;
    float room;
    const char *prefix, *suffix, *empty, *font;
    bool stacked, zero, axis, grid, values, dots;
    float stroke, fill, space, thickness;
    const VividColor *colors;
    VividColor text, dimmed, lines, surface, hover, primary;
    VvChartSpot *spot;
    const double *read;
} VvChart;

typedef struct {
    const VividSeries *series;
    size_t series_count, category_count;
    const char *const *categories;
} VvChartSource;
VvChartSource vv_chart_source(const VividSeries *series, size_t count, const char *const *categories,
                              size_t category_count);
double vv_chart_value(const VividSeries *series, size_t i);
bool vv_chart_load(Vivid *ui, VvChart *chart, const VvChartSource *source, float width);
const char *vv_chart_name(Vivid *ui, const VvChartSource *source, size_t i);
float vv_chart_room(const Vivid *ui, VividKey key);

typedef struct { VividRect rect; VividChartAxis scale; } VvPlot;
VvPlot vv_chart_plot(Vivid *ui, const VvChart *chart, VividRect bounds);
float vv_chart_y(const VvPlot *plot, double value);
float vv_chart_x(const VvChart *chart, const VvPlot *plot, size_t position);
size_t vv_chart_at(const VvChart *chart, const VvPlot *plot, float x);
size_t vv_chart_pick(const VvChart *chart, size_t position);

VividRect vv_chart_bar(const Vivid *ui, const VvChart *chart, const VvPlot *plot, size_t pick, size_t group);

VividText vv_chart_text(const VvChart *chart, const char *text);
void vv_chart_names(Vivid *ui, const VvChart *chart, const VvPlot *plot, VividRect bounds);
void vv_chart_bars(Vivid *ui, const VvChart *chart, const VvPlot *plot);
void vv_chart_lines(Vivid *ui, const VvChart *chart, const VvPlot *plot);
void vv_chart_bands(Vivid *ui, const VvChart *chart, const VvPlot *plot);
void vv_chart_labels(Vivid *ui, const VvChart *chart, const VvPlot *plot);
void vv_chart_behind(Vivid *ui, const VvChart *chart, const VvPlot *plot);
void vv_chart_cursor(Vivid *ui, const VvChart *chart, const VvPlot *plot);
void vv_chart_ticks(Vivid *ui, const VvChart *chart, const VvPlot *plot);
float vv_chart_snap(const Vivid *ui, float at);
void vv_chart_marker(Vivid *ui, VividPoint at, float radius, VividColor color, VividColor surface);
void vv_chart_nothing(Vivid *ui, VividId canvas, const char *text);
void vv_chart_fill(Vivid *ui, const VividPoint *top, const VividPoint *bottom,
                   size_t count, VividColor color);

typedef double (*VvValue)(const void *source, size_t i);
VvVertex *vv_chart_thin(Vivid *ui, VvValue value, const void *source, size_t count,
                        size_t columns, size_t *length);

typedef struct { const char *name, *value, *extra; VividColor color; } VvEntryRow;
typedef struct { const char *label, *empty; bool any, legend, hover; VividNode box; float height; } VvStage;
VividId vv_chart_stage(Vivid *ui, VividId parent, const VvWire *wire, VvStage stage, const VvEntryRow *rows,
                       size_t count, VividPaint paint, VividHandler handler, void *context);
void vv_chart_legend(Vivid *ui, VividId parent, const VvEntryRow *rows, size_t count, bool column);
void vv_chart_tip(Vivid *ui, VividId canvas, VividKey key, VividRect area, VividAnchor anchor,
                  const char *title, const VvEntryRow *rows, size_t count);
void vv_chart_ring(Vivid *ui, VividId canvas, VividKey key);
void vv_chart_note(Vivid *ui, VividId canvas, VividRole role, const char *text);
enum { VV_NOTES = 100 };

typedef struct {
    const char *label;
    const VividSeries *series;
    size_t series_count;
    const char *const *categories;
    size_t category_count;
    VividSeries single;
    const char *prefix, *suffix, *empty;
    bool values, no_axis, no_grid, no_legend, no_hover, varied;
    const VividColor *colors;
    size_t color_count;
} VvPlan;
#define VV_PLAN(p) ((VvPlan){.label = (p).label, .series = (p).series, .series_count = (p).series_count, \
    .categories = (p).categories, .category_count = (p).category_count, .prefix = (p).prefix, .suffix = (p).suffix, \
    .single = {.values = (p).data, .count = (p).data ? (p).count : 0, .color = (p).color}, .empty = (p).empty, \
    .values = (p).values, .no_axis = (p).no_axis, .no_grid = (p).no_grid, .no_legend = (p).no_legend, .no_hover = (p).no_hover})
VividId vv_chart_make(Vivid *ui, VividId parent, VividNode box, VvChart chart, VvPlan plan);

#endif
