#include "../page.h"

#include <math.h>

enum { DAYS = 1, SLICE };
static int64_t day = -1;

static const char *const week[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
static const double memories[] = {18, 25, 12, 31, 27, 8, 14};
static const char *const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun"};
static const double north[] = {42000, 51000, 38500, 61200, 58000, 67300}, south[] = {31000, 28500, 35200,
    40100, 44800, 39900}, west[] = {12400, 15800, 18300, 16900, 22100, 26400};
static const VividSeries regions[] = {
    {.name = "North", .values = north, .count = 6}, {.name = "South", .values = south, .count = 6},
    {.name = "West", .values = west, .count = 6},
};
static const char *const teams[] = {"Design", "Platform engineering", "Customer support", "Research"};
static const double change[] = {4.5, -2.1, 7.8, -5.2};
static const char *const hours[] = {"00:00", "02:00", "04:00", "06:00", "08:00", "10:00", "12:00", "14:00",
    "16:00", "18:00", "20:00", "22:00"};
static const double fast[] = {42, 38, 35, 41, 78, 96, 88, 91, 102, 84, 61, 47}, slow[] = {120, 112, 98, 105,
    190, 240, NAN, NAN, 232, 201, 160, 131};
static const VividSeries latency[] = {{.name = "Median", .values = fast, .count = 12},
    {.name = "95th percentile", .values = slow, .count = 12}};
static const double photos[] = {12, 14, 15, 19, 24, 26}, videos[] = {8, 9, 13, 14, 20, 27},
    files[] = {5, 5, 6, 8, 8, 9};
static const VividSeries storage[] = {{.name = "Photos", .values = photos, .count = 6}, {.name = "Videos",
    .values = videos, .count = 6}, {.name = "Documents", .values = files, .count = 6}};
static const VividSlice disk[] = {{"Photos", 128.4, {0}}, {"Videos", 86.2, {0}}, {"Applications", 54, {0}},
    {"Documents", 21.7, {0}}, {"Other", 9.3, VV_GRAY}};
static const double trend[] = {4, 6, 5, 9, 8, 12, 11, 15, 14, 19};

static double sensor(size_t i, void *context) {
    const double at = (double)i / 9000, noise = (double)((i * 2654435761u) % 1000) / 1000;
    (void)context;
    return 40 + 18 * sin(at) + 6 * sin(at * 7) + 5 * noise + (i % 23011 == 0 ? 30 : 0);
}

static VividDot dots[2][60];
static const VividDots crowd[] = {{.name = "Free plan", .dots = dots[0], .count = 60}, {.name = "Paid plan",
    .dots = dots[1], .count = 60}};
static void scatter(void) {
    for (unsigned k = 0; k < 2; ++k)
        for (unsigned i = 0; i < 60; ++i) {
            const double a = (double)((i * 7919u + k * 104729u) % 997u) / 997,
                b = (double)((i * 6101u + k * 3571u) % 991u) / 991;
            dots[k][i] = (VividDot){5 + a * (k ? 55 : 35), 10 + a * (k ? 60 : 20) + b * 22};
        }
}

#define Named(name) Column(.gap = 8, .align = VV_STRETCH) VV_INSIDE(named(ui, parent, name))
static VividId named(Vivid *ui, VividId parent, const char *name) {
    vivid_label(ui, parent, (VividLabel){.text = name, .size = VV_SM, .weight = 500});
    return vivid_node(ui, parent, (VividNode){.align = VV_STRETCH});
}

static void bars(Vivid *ui, VividId parent) {
    Section("BarChart") {
        Named("Memories per day") BarChart("Memories per day", .data = memories, .count = 7,
            .categories = week, .values = true, .action = DAYS);
        Label(day < 0 ? "Press a bar." : vivid_format(ui, "%s was pressed.", week[day]),
            .size = VV_SM, .color = VV_DIMMED);
        Grid(.columns = 2, .gap = 32) {
            Named("Sales by region") BarChart("Sales by region", .series = regions, .series_count = 3,
                .categories = months, .prefix = "$");
            Named("Sales in total") BarChart("Sales in total", .series = regions, .series_count = 3,
                .categories = months, .prefix = "$", .stacked = true, .values = true);
            Named("Change by team") BarChart("Change by team", .data = change, .count = 4,
                .categories = teams, .suffix = "%", .values = true, .color = VV_TEAL);
            Named("A color for each") BarChart("A color for each", .data = memories, .count = 7,
                .categories = week, .varied = true, .no_axis = true, .no_grid = true);
        }
    }
}

static void view(Vivid *ui, VividId parent) {
    if (dots[0][0].x == 0) scatter();
    bars(ui, parent);
    Section("LineChart") Grid(.columns = 2, .gap = 32) {
        Named("Response time") LineChart("Response time", .series = latency, .series_count = 2,
            .categories = hours, .suffix = " ms");
        Named("Memories this week") LineChart("Memories this week", .data = memories, .count = 7,
            .categories = week, .fill = true, .dots = true, .values = true);
        Named("100,000 readings") LineChart("100,000 readings", .series = &(VividSeries){.at = sensor,
            .count = 100000}, .series_count = 1, .suffix = " \u00b0C", .stroke = 1);
        Named("Nothing yet") LineChart("Nothing yet", .categories = week);
    }
    Section("AreaChart") Grid(.columns = 2, .gap = 32) {
        Named("Storage") AreaChart("Storage", .series = storage, .series_count = 3,
            .categories = months, .suffix = " GB");
        Named("Response time overlaid") AreaChart("Response time overlaid", .series = latency,
            .series_count = 2, .categories = hours, .suffix = " ms", .overlaid = true);
    }
    Section("PieChart") Row(.row_gap = 24, .column_gap = 48, .wrap = true, .align = VV_CENTER) {
        PieChart("Disk use", .slices = disk, .count = 5, .suffix = " GB", .values = true, .action = SLICE);
        PieChart("Disk use in total", .slices = disk, .count = 5, .hole = 0.68f, .suffix = " GB") {
            Label("299.6 GB", .size = VV_LG);
            Label("of 512 GB", .size = VV_XS, .color = VV_DIMMED);
        }
        PieChart("No slices", .diameter = 120);
    }
    Section("ScatterChart")
        ScatterChart("Sessions", .series = crowd, .series_count = 2, .x_label = "Days since joining",
            .y_label = "Minutes a day");
    Section("Sparkline") Examples() {
        Sparkline(trend, .count = 10, .label = "Signups");
        Sparkline(trend, .count = 10, .label = "Signups filled", .fill = true,
            .last = true, .color = VV_TEAL);
        Sparkline(change, .count = 4, .label = "Change", .stroke = 1.5f, .color = VV_RED,
            .width = 80, .height = 24);
        Sparkline(NULL, .label = "Empty");
    }
}

static bool update(VividEvent e) {
    if (e.kind == VV_PRESS && e.action == DAYS) { day = e.index; return true; }
    return false;
}

const Page page_chart = {"Charts", "chart-line", view, update};
