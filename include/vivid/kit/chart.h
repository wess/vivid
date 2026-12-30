#ifndef VIVID_KIT_CHART_H
#define VIVID_KIT_CHART_H

#include <vivid/kit/base.h>

/* Values that share the positions of a chart. Values that aren't finite leave a gap. */
typedef double (*VividValueAt)(size_t position, void *context);
typedef struct {
    const char *name;
    const double *values;
    size_t count;
    VividValueAt at; /* Gives the values in place of the array. Runs with the view. */
    void *context;   /* For at. */
    VividColor color; /* The next color of the palette by default. */
} VividSeries;
enum { VV_CHART_SERIES = 32 }; /* Most series in one chart. The rest are left out. */

/* Members of the charts that have an axis of values. Point at a chart, or move through it with
   the arrow keys, to read the values of one position. */
#define VV_CHART \
    const char *label; /* Names the chart for assistive technology. */ \
    const VividSeries *series; \
    size_t series_count; \
    const double *data; /* Values of a single series, in place of series. */ \
    size_t count; \
    const char *const *categories; \
    size_t category_count; /* One for each position by default. */ \
    const char *prefix, *suffix; /* Around each value, such as "$" or " ms". */ \
    const char *empty;  /* Shown without values. "No data" by default. */ \
    bool values;        /* Writes the values on the chart, where they have room. */ \
    bool no_axis, no_grid, no_legend, no_hover

/* These charts send VV_PRESS when a position is pressed, with the position in index and its name
   in text. They fill their parent's width, and are 220 high by default. */

typedef struct {
    VV_BOX;
    VV_SEND;
    VV_CHART;
    bool stacked;  /* Bars go on top of each other instead of side by side. */
    float space;   /* Share that stays empty, up to 0.9. 0.3 by default, and none below zero. */
    float thickness; /* The widest a bar gets. 32 by default. */
    const VividColor *colors; /* For the bars of a single series, one after another. */
    size_t color_count;
    bool varied; /* Gives each bar of a single series the next color of the palette. */
    VividColor color; /* For a single series. The primary color by default. */
} VividBarChart;
VividId vivid_barchart(Vivid *ui, VividId parent, VividBarChart p);
#define BarChart(...) VV_MAKE_TEXT(vivid_barchart, VividBarChart, label, __VA_ARGS__)

typedef struct {
    VV_BOX;
    VV_SEND;
    VV_CHART;
    float stroke;  /* 2 by default. */
    bool fill;     /* Tints the area down to zero, which is then on the axis. */
    bool dots;     /* Marks the points. */
    VividColor color; /* For a single series. The primary color by default. */
} VividLineChart;
VividId vivid_linechart(Vivid *ui, VividId parent, VividLineChart p);
#define LineChart(...) VV_MAKE_TEXT(vivid_linechart, VividLineChart, label, __VA_ARGS__)

/* Areas from zero. Values below zero count as zero in a stack. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VV_CHART;
    bool overlaid; /* Areas go behind each other instead of on top of each other. */
    float stroke;  /* 1.5 by default. */
    VividColor color; /* For a single series. The primary color by default. */
} VividAreaChart;
VividId vivid_areachart(Vivid *ui, VividId parent, VividAreaChart p);
#define AreaChart(...) VV_MAKE_TEXT(vivid_areachart, VividAreaChart, label, __VA_ARGS__)

typedef struct { double x, y; } VividDot;
typedef struct {
    const char *name;
    const VividDot *dots;
    size_t count;
    VividColor color; /* The next color of the palette by default. */
} VividDots;
/* Points on two axes. Sends VV_PRESS with the point's position in index, the series in value,
   and data pointing to the VividDot. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label; /* Names the chart for assistive technology. */
    const VividDots *series;
    size_t series_count;
    float marker; /* Width of a point. 8 by default. */
    const char *x_label, *y_label;
    const char *x_prefix, *x_suffix, *y_prefix, *y_suffix; /* Around the values of an axis. */
    const char *empty; /* Shown without points. "No data" by default. */
    bool no_axis, no_grid, no_legend, no_hover;
} VividScatterChart;
VividId vivid_scatterchart(Vivid *ui, VividId parent, VividScatterChart p);
#define ScatterChart(...) VV_MAKE_TEXT(vivid_scatterchart, VividScatterChart, label, __VA_ARGS__)

typedef struct {
    const char *label;
    double value;     /* Slices below zero are left out. */
    VividColor color; /* The next color of the palette by default. */
} VividSlice;
/* Shares of a whole. A block of children goes in the middle, such as a total inside a donut.
   Sends VV_PRESS with the slice's position in index and its label in text. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label; /* Names the chart for assistive technology. */
    const VividSlice *slices;
    size_t count;
    float hole;        /* Share of the radius that is empty, from 0 to 0.95. */
    float diameter;    /* 160 by default. */
    const char *prefix, *suffix; /* Around each value, such as "$" or " GB". */
    const char *empty; /* Shown without slices. "No data" by default. */
    bool values;       /* Writes each value and share in the legend. */
    bool no_legend, no_hover;
} VividPieChart;
VividId vivid_piechart(Vivid *ui, VividId parent, VividPieChart p);
#define PieChart(...) VV_MAKE_TEXT(vivid_piechart, VividPieChart, label, __VA_ARGS__)

/* A small line without axes, for a table or a line of text. */
typedef struct {
    VV_BOX;
    const char *label; /* Describes the values to assistive technology. */
    const double *data;
    size_t count;
    float stroke;      /* 2 by default. */
    bool fill;         /* Tints the area below the line. */
    bool last;
    VividColor color; /* The primary color by default. */
} VividSparkline; /* 120 by 32 by default. */
VividId vivid_sparkline(Vivid *ui, VividId parent, VividSparkline p);
#define Sparkline(...) VV_MAKE_TEXT(vivid_sparkline, VividSparkline, data, __VA_ARGS__)

/* For charts that you draw yourself. Its ticks are whole steps of 1, 2 or 5 times a power of ten.
   Target is about how many there are. */
enum { VV_CHART_TICKS = 12 }; /* The most. */
typedef struct { double low, high, step; int count; } VividChartAxis;
VividChartAxis vivid_chart_axis(double low, double high, int target);
double vivid_chart_tick(const VividChartAxis *axis, int i); /* The value of a tick, from the lowest. */
/* A tick as short text, such as 1.5M, and any value in full. Prefix and suffix can be NULL. The
   texts last until the next frame. */
const char *vivid_chart_label(Vivid *ui, const VividChartAxis *axis, double value,
                              const char *prefix, const char *suffix);
const char *vivid_chart_value(Vivid *ui, double value, const char *prefix, const char *suffix);

#endif
