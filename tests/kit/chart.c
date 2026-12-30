#include "../check.h"

#include <time.h>
#include <vivid/kit.h>
#include "../../src/kit/chart/chart.h"

enum { MANY = 100000 };
static double big[MANY];
static VividDot cloud[MANY];

typedef struct {
    int scene;
    bool disabled;
    unsigned sent;
    VividEvent last;
    char text[32];
    VividDot dot;
} State;

static const char *const days[] = {"Mon", "Tue", "Wed", "Thu"};
static const double some[] = {18, 25, 12, 31}, mixed[] = {4, -6, NAN, 0}, tiny[] = {1e-7, 3e-7},
    wild[] = {INFINITY, 5, -INFINITY, NAN}, huge[] = {1e308, -1e308, 1e307}, none[] = {NAN, NAN},
    equal[] = {7, 7, 7}, zero[] = {0, 0, 0};
static const VividSeries pair[] = {{.name = "New", .values = some, .count = 4}, {.name = "Gone",
    .values = mixed, .count = 4}};
static const VividSlice slices[] = {{"Half", 50, {0}}, {"Quarter", 25, {0}}, {"Bad", -3, {0}}, {"Odd", NAN,
    {0}}, {"Last", 25, {0}}};
static const VividDot few[] = {{0, 0}, {10, 10}, {5, 2}, {NAN, 1}, {3, INFINITY}};

static double wave(size_t i, void *context) { return *(const double *)context * sin((double)i / 50); }

static void all(Vivid *ui, VividId parent, const char *name, const double *data, size_t count) {
    const VividSeries two[] = {{.name = "A", .values = data, .count = count}, {.name = "B",
        .values = data, .count = count / 2}};
    Column(.key = name, .gap = 4, .align = VV_STRETCH) {
        BarChart("Bars", .data = data, .count = count, .values = true, .height = 90);
        BarChart("Grouped", .series = two, .series_count = 2, .height = 90, .values = true);
        BarChart("Stacked", .series = two, .series_count = 2, .stacked = true, .height = 90, .values = true);
        LineChart("Line", .data = data, .count = count, .values = true, .dots = true,
            .fill = true, .height = 90);
        AreaChart("Areas", .series = two, .series_count = 2, .height = 90, .values = true);
        AreaChart("Overlaid", .series = two, .series_count = 2, .overlaid = true, .height = 90);
        Sparkline(data, .count = count, .fill = true, .last = true);
    }
}

static void view(Vivid *ui, const void *context) {
    const State *s = context;
    static double loud = 30;
    Column(.padding = 20, .gap = 10, .width = 500, .align = VV_STRETCH) {
        if (s->scene == 0) {
            BarChart("Days", .key = "bars", .data = some, .count = 4, .categories = days, .action = 1,
                .suffix = " h", .disabled = s->disabled);
            BarChart("Stack", .key = "stack", .series = pair, .series_count = 2, .categories = days,
                .category_count = 3, .stacked = true, .action = 2);
            LineChart("Lines", .key = "lines", .series = pair, .series_count = 2,
                .categories = days, .action = 3);
            PieChart("Pie", .key = "pie", .slices = slices, .count = 5, .action = 4,
                .values = true) Label("In the middle");
            ScatterChart("Dots", .key = "dots", .series = &(VividDots){.name = "Trips", .dots = few,
                .count = 5}, .series_count = 1, .x_label = "Distance", .y_label = "Time", .action = 5);
            Sparkline(some, .count = 4, .label = "Trend");
        } else if (s->scene == 1) {
            all(ui, parent, "mixed", mixed, 4);
            all(ui, parent, "wild", wild, 4);
            all(ui, parent, "huge", huge, 3);
            all(ui, parent, "tiny", tiny, 2);
        } else if (s->scene == 2) {
            all(ui, parent, "one", some, 1);
            all(ui, parent, "equal", equal, 3);
            all(ui, parent, "zero", zero, 3);
            all(ui, parent, "none", none, 2);
            all(ui, parent, "nothing", NULL, 9);
            BarChart("Null series", .series = NULL, .series_count = 5);
            LineChart(NULL, .series = &(VividSeries){.name = "Count without values", .count = 5},
                .series_count = 1, .categories = NULL);
            PieChart("No slices", .slices = NULL, .count = 4);
            PieChart("One slice", .slices = slices, .count = 1, .hole = 0.99f);
            ScatterChart("One dot", .series = &(VividDots){.dots = few, .count = 1}, .series_count = 1);
            ScatterChart("No dots", .series = &(VividDots){.dots = NULL, .count = 9}, .series_count = 1);
            BarChart("Narrow", .key = "narrow", .data = some, .count = 4, .categories = days, .width = 9,
                .height = 9, .values = true);
        } else if (s->scene == 3) {
            all(ui, parent, "big", big, MANY);
            LineChart("Wave", .key = "wave", .series = &(VividSeries){.at = wave, .context = &loud,
                .count = MANY}, .series_count = 1);
            ScatterChart("Cloud", .key = "cloud", .series = &(VividDots){.dots = cloud, .count = MANY},
                .series_count = 1);
        } else {
            VividSeries many[40];
            for (int i = 0; i < 40; ++i) many[i] = (VividSeries){.name = "Same", .values = some, .count = 4};
            BarChart("Many", .key = "many", .series = many, .series_count = 40, .categories = days);
        }
    }
}

static bool update(void *context, VividEvent e) {
    State *s = context;
    if (e.kind != VV_PRESS) return false;
    s->sent++;
    s->last = e;
    if (e.data) s->dot = *(const VividDot *)e.data;
    snprintf(s->text, sizeof(s->text), "%s", e.text ? e.text : "");
    return true;
}

static double now;
static bool still(const Vivid *ui) { return !vivid_changed(ui) && !isfinite(vivid_deadline(ui)); }
static void frame(Vivid *ui) { vivid_frame(ui, 540, 2400, 2, now += 0.016); }
static void settle(Vivid *ui) { for (int i = 0; i < 6; ++i) frame(ui); }
static void hover(Vivid *ui, float x, float y) { vivid_pointer(ui, x, y, -1); frame(ui); frame(ui); }
static void click(Vivid *ui, float x, float y) {
    hover(ui, x, y);
    vivid_pointer(ui, x, y, 1);
    frame(ui);
    vivid_pointer(ui, x, y, 0);
    frame(ui);
}

static void press(Vivid *ui, VividKeyboardKey k) { vivid_keyboard(ui, k, 0); frame(ui); }

static size_t shows(Vivid *ui, const char *words) {
    char *text = tree_text(ui);
    size_t found = 0;
    for (const char *at = text; (at = strstr(at, words)); at += strlen(words)) found++;
    free(text);
    return found;
}

static void scales(void) {
    VividChartAxis s = vivid_chart_axis(0, 100, 5);
    CHECK(s.low == 0 && s.high == 100 && s.step == 20 && s.count == 6);
    s = vivid_chart_axis(-3, 14, 5);
    CHECK(s.low == -5 && s.high == 15 && s.step == 5 && s.count == 5 && vivid_chart_tick(&s, 1) == 0);
    s = vivid_chart_axis(0, 0.9, 4);
    NEAR(s.step * 10, 2);
    CHECK(fabs(s.high - 1) < 1e-9);
    s = vivid_chart_axis(7, 7, 5);
    CHECK(s.low < 7 && s.high > 7 && s.low >= 0);
    s = vivid_chart_axis(0, 0, 5);
    CHECK(s.low < 0 && s.high > 0);
    static const double odd[] = {0, -1e300, 1e300, 1e-300, 5e-324, NAN, INFINITY, -INFINITY, 1e16,
        1e16 + 2, 123456789.123};
    enum { N = sizeof(odd) / sizeof(*odd) };
    for (int a = 0; a < N; ++a)
        for (int b = 0; b < N; ++b)
            for (int target = -1; target < 40; target += 5) {
                s = vivid_chart_axis(odd[a], odd[b], target);
                const double low = fmin(vv_chart_safe(odd[a]), vv_chart_safe(odd[b])),
                    high = fmax(vv_chart_safe(odd[a]), vv_chart_safe(odd[b]));
                const bool good = isfinite(s.low) && isfinite(s.high) && s.high > s.low && s.step > 0 &&
                    s.count >= 2 && s.count <= VV_CHART_TICKS
                    && s.low <= low + s.step * 1e-6 && s.high >= high - s.step * 1e-6;
                CHECK(good);
                if (!good)
                    fprintf(stderr, "  %g %g %d: %g %g by %g, %d\n", odd[a], odd[b], target, s.low,
                        s.high, s.step, s.count);
            }
}

static void words(Vivid *ui) {
    VividChartAxis s = vivid_chart_axis(0, 2000000, 5);
    CHECK(!strcmp(vivid_chart_label(ui, &s, 1500000, "$", NULL), "$1.5M") &&
        !strcmp(vivid_chart_label(ui, &s, 0, "$", NULL), "$0"));
    s = vivid_chart_axis(0, 50000, 5);
    CHECK(!strcmp(vivid_chart_label(ui, &s, 20000, NULL, " ms"), "20k ms"));
    s = vivid_chart_axis(0, 5000, 5);
    CHECK(!strcmp(vivid_chart_label(ui, &s, 2000, NULL, NULL), "2,000"));
    s = vivid_chart_axis(-1, 1, 5);
    CHECK(!strcmp(vivid_chart_label(ui, &s, -0.5, NULL, "%"), "-0.5%"));
    CHECK(!strcmp(vivid_chart_value(ui, 1234.5, "$", NULL), "$1,234.5") &&
        !strcmp(vivid_chart_value(ui, 0.01234, NULL, NULL), "0.0123"));
    char longer[300];
    memset(longer, 'x', sizeof(longer) - 1);
    longer[sizeof(longer) - 1] = 0;
    CHECK(strlen(vivid_chart_value(ui, 5, NULL, longer)) == 300);
    const VividChartAxis none = {0}, odd = {NAN, INFINITY, -INFINITY, -4};
    const double values[] = {0, NAN, INFINITY, -INFINITY, 1e308, 5e-324, 12};
    for (unsigned i = 0; i < sizeof(values) / sizeof(*values); ++i) {
        CHECK(*vivid_chart_label(ui, &none, values[i], NULL, NULL) &&
            *vivid_chart_label(ui, &odd, values[i], NULL, NULL));
        CHECK(*vivid_chart_label(ui, NULL, values[i], NULL, NULL) &&
            *vivid_chart_value(ui, values[i], NULL, NULL));
    }
    CHECK(vivid_chart_tick(NULL, 3) == 0);
    const VividTheme *t = vivid_theme(ui);
    static const VividHue order[] = {VV_HUE_BLUE, VV_HUE_TEAL, VV_HUE_GRAPE, VV_HUE_ORANGE,
        VV_HUE_GREEN, VV_HUE_RED};
    for (size_t i = 0; i < 6; ++i) {
        const VividColor a = vv_chart_color(t, (VividColor){0}, i),
            b = vivid_shade(ui, order[i], t->dark ? 4 : 6);
        CHECK(!memcmp(&a, &b, sizeof(a)));
    }
}

static double at(const void *source, size_t i) { return ((const double *)source)[i]; }

static void thinning(Vivid *ui) {
    size_t n = 0;
    VvVertex *line = vv_chart_thin(ui, at, big, MANY, 500, &n);
    double low = INFINITY, high = -INFINITY, seen_low = INFINITY, seen_high = -INFINITY;
    for (size_t i = 0; i < MANY; ++i) if (isfinite(big[i])) {
        low = fmin(low, big[i]);
        high = fmax(high, big[i]);
    }
    for (size_t i = 0; i < n; ++i) {
        seen_low = fmin(seen_low, line[i].value);
        seen_high = fmax(seen_high, line[i].value);
        CHECK(!i || line[i].at > line[i - 1].at);
    }
    CHECK(n <= 2000 && n > 500 && seen_low == low && seen_high == high && line[n - 1].at == MANY - 1);
    line = vv_chart_thin(ui, at, mixed, 4, 500, &n);
    CHECK(n == 3 && line[0].gap && !line[1].gap && line[2].gap && line[2].at == 3);
    CHECK(!vv_chart_thin(ui, at, NULL, 0, 500, &n) && n == 0);
    vv_chart_thin(ui, at, none, 2, 500, &n);
    CHECK(n == 0);
}

static void bars(Vivid *ui, State *s) {
    const VividRect r = rect_of(ui, "bars");
    CHECK(r.w == 460 && shows(ui, "Mon: 18 h") == 1 && shows(ui, "Thu: 31 h") == 1);
    CHECK(shows(ui, "Mon: New 18, Gone 4, Total 22") && shows(ui, "Wed: New 12\""));
    hover(ui, r.x + r.w - 20, r.y + 60);
    CHECK(shows(ui, "\"tooltip\"") == 1);
    hover(ui, r.x + r.w - 20, r.y + r.h + 4);
    CHECK(!shows(ui, "\"tooltip\""));
    click(ui, r.x + r.w / 2 - 20, r.y + 60);
    CHECK(s->sent == 1 && s->last.action == 1 && s->last.index == 1 && !strcmp(s->text, "Tue"));
    vivid_pointer(ui, 2, 2, -1);
    frame(ui);
    CHECK(vivid_focus(ui, "bars"));
    press(ui, VV_RIGHT);
    press(ui, VV_RIGHT);
    press(ui, VV_RIGHT);
    press(ui, VV_ENTER);
    CHECK(s->last.index == 2 && !strcmp(s->text, "Wed"));
    press(ui, VV_END);
    press(ui, VV_RIGHT);
    press(ui, VV_SPACE);
    CHECK(s->last.index == 3 && shows(ui, "\"tooltip\"") == 1);
    press(ui, VV_ESCAPE);
    CHECK(!shows(ui, "\"tooltip\""));
    const unsigned sent = s->sent;
    press(ui, VV_ENTER);
    CHECK(s->sent == sent);
    press(ui, VV_HOME);
    press(ui, VV_TAB);
    CHECK(!shows(ui, "\"tooltip\""));
    vivid_focus(ui, "stack");
    press(ui, VV_HOME);
    press(ui, VV_ENTER);
    CHECK(s->last.action == 2 && s->last.index == 0 && !strcmp(s->text, "Mon"));
    press(ui, VV_TAB);
    s->disabled = true;
    frame(ui);
    click(ui, r.x + r.w / 2, r.y + 60);
    CHECK(s->last.action == 2 && !vivid_focus(ui, "bars"));
    s->disabled = false;
    vivid_pointer(ui, 2, 2, -1);
    settle(ui);
    CHECK(still(ui));
}

static void others(Vivid *ui, State *s) {
    VividRect r = rect_of(ui, "lines");
    click(ui, r.x + r.w - 6, r.y + 40);
    CHECK(s->last.action == 3 && s->last.index == 3 && shows(ui, "\"tooltip\"") == 1);
    r = rect_of(ui, "pie");
    const float middle_x = r.x + r.w / 2, middle_y = r.y + r.h / 2;
    CHECK(shows(ui, "Half: 50, 50%") == 1 && shows(ui, "Last: 25, 25%") == 1 && !shows(ui, "Bad") &&
        shows(ui, "In the middle"));
    click(ui, middle_x + 40, middle_y);
    CHECK(s->last.action == 4 && s->last.index == 0 && !strcmp(s->text, "Half"));
    click(ui, middle_x - 30, middle_y - 30);
    CHECK(s->last.index == 4 && !strcmp(s->text, "Last"));
    const unsigned sent = s->sent;
    click(ui, r.x + 3, r.y + 3);
    CHECK(s->sent == sent);
    vivid_focus(ui, "pie");
    press(ui, VV_LEFT);
    press(ui, VV_LEFT);
    press(ui, VV_ENTER);
    CHECK(s->last.index == 1);
    r = rect_of(ui, "dots");
    CHECK(shows(ui, "Trips: Distance 10, Time 10") == 1);
    vivid_focus(ui, "dots");
    press(ui, VV_END);
    press(ui, VV_ENTER);
    CHECK(s->last.action == 5 && s->last.index == 2 && s->dot.x == 5 && s->dot.y == 2);
    press(ui, VV_ESCAPE);
    hover(ui, r.x + 60, r.y + 40);
    CHECK(!shows(ui, "\"tooltip\""));
    hover(ui, r.x + r.w - 10, r.y + 28);
    CHECK(shows(ui, "\"tooltip\"") == 1);
    CHECK(shows(ui, "Trend: last 31, lowest 12, highest 31") == 1);
    vivid_pointer(ui, 2, 2, -1);
    settle(ui);
    CHECK(still(ui));
}

static void sweep(Vivid *ui, State *s, int scene) {
    s->scene = scene;
    settle(ui);
    CHECK(still(ui));
    for (float y = 5; y < 2400; y += 37) for (float x = 15; x < 520; x += 101) {
        vivid_pointer(ui, x, y, -1);
        frame(ui);
    }
    for (int i = 0; i < 40; ++i) {
        press(ui, VV_TAB);
        press(ui, VV_LEFT);
        press(ui, VV_RIGHT);
        press(ui, VV_PAGE_DOWN);
        press(ui, VV_END);
    }
    vivid_pointer(ui, 2, 2, -1);
    settle(ui);
    CHECK(still(ui));
}

static void large(Vivid *ui, State *s) {
    s->scene = 3;
    settle(ui);
    CHECK(shows(ui, "100,000 positions, from") == 7 && shows(ui, "100,000 points, x from") == 1);
    const VividStats stats = vivid_stats(ui);
    CHECK(stats.nodes < 400 && !stats.overflow);
    struct timespec a, b;
    timespec_get(&a, TIME_UTC);
    for (int i = 0; i < 10; ++i) frame(ui);
    timespec_get(&b, TIME_UTC);
    const double each = ((double)(b.tv_sec - a.tv_sec) * 1e3 + (double)(b.tv_nsec - a.tv_nsec) / 1e6) / 10;
    printf("Eight charts of 100,000 points: %.1f ms a frame\n", each);
    CHECK(each < 400);
    vivid_focus(ui, "wave");
    press(ui, VV_END);
    press(ui, VV_LEFT);
    CHECK(shows(ui, "\"tooltip\"") == 1);
    sweep(ui, s, 3);
}

static float bar_space;
static void spaced(Vivid *ui, const void *data) {
    (void)data;
    BarChart("Days", .data = equal, .count = 3, .color = VV_RGBA(0x123456, 1), .space = bar_space,
        .thickness = 1000, .width = 330, .height = 100);
}

static float between(float space) {
    bar_space = space;
    Vivid *ui = vivid_create(&(VividApp){.view = spaced}, NULL);
    for (int i = 0; i < 3; ++i) vivid_frame(ui, 400, 200, 1, 1 + i);
    float last = -1, gap = -1;
    for (unsigned i = 0; i < ui->instance_count; ++i) {
        const VvInstance *b = &ui->instances[i];
        if (b->fill != vv_pack(VV_RGBA(0x123456, 1), 0) || b->rect.h < 20) continue;
        if (last >= 0) gap = b->rect.x - last;
        last = b->rect.x + b->rect.w;
    }
    vivid_destroy(ui);
    return gap;
}

static void spaces(void) {
    CHECK(between(0) == between(0.3f) && between(0) > 20 && between(0.1f) < between(0) && between(0.1f) > 1);
    CHECK(fabsf(between(-1)) <= 1);
}

static void broad_view(Vivid *ui, const void *data) {
    (void)data;
    LineChart("Broad", .data = some, .count = 4, .color = VV_RGBA(0x123456, 0.5f),
        .width = 2200, .height = 200);
}

static void broad(void) {
    Vivid *ui = vivid_create(&(VividApp){.view = broad_view}, NULL);
    for (int i = 0; i < 5; ++i) {
        vivid_frame(ui, 2300, 400, 2, 1 + i);
        float wide = 0;
        for (unsigned k = 0; k < ui->instance_count; ++k)
            if (ui->instances[k].fill == vv_pack(VV_RGBA(0x123456, 0.5f), 0) &&
                ui->instances[k].params[1] == VV_KIND_MASK)
                wide += ui->instances[k].rect.w;
        CHECK(!vivid_stats(ui).overflow && wide > 2000 && wide < 4400);
    }
    vivid_destroy(ui);
}

int main(void) {
    spaces();
    broad();
    for (size_t i = 0; i < MANY; ++i) {
        big[i] = i % 977 == 0 ? NAN : 40 * sin((double)i / 9000) + (double)((i * 2654435761u) % 100) / 10 +
            (i == 61234 ? 500 : 0);
        cloud[i] = (VividDot){(double)((i * 7919u) % 10007u), (double)((i * 104729u) % 9973u)};
    }
    State s = {0};
    const VividApp app = {.view = view, .update = update};
    Vivid *ui = vivid_create(&app, &s);
    scales();
    settle(ui);
    words(ui);
    thinning(ui);
    bars(ui, &s);
    others(ui, &s);
    sweep(ui, &s, 0);
    sweep(ui, &s, 1);
    CHECK(shows(ui, "Bars") && !shows(ui, "nan") && !shows(ui, "inf"));
    sweep(ui, &s, 2);
    CHECK(shows(ui, "No data") >= 10);
    large(ui, &s);
    sweep(ui, &s, 4);
    vivid_destroy(ui);
    return REPORT("Chart");
}
