#include "check.h"
#include "../src/paint/path.h"

enum { W = 200, H = 100 };
static const VividColor white = {1, 1, 1, 1}, faint = {1, 1, 1, 0.5f}, red = {1, 0, 0,
    1}, blue = {0, 0, 1, 1};
static VividPath *path;
static VividPoint at;
static float stroke, zoom = 1, density = 1;
static bool even, brushed;
static uint8_t pixels[W * H * 4];

static void paint(Vivid *ui, VividRect bounds, void *context) {
    (void)bounds; (void)context;
    if (brushed)
        vivid_draw_path(ui, path, (VividPathStyle){.at = at, .fill = red, .gradient = blue,
            .gradient_angle = 90, .use_gradient = true});
    else if (stroke > 0) vivid_draw_stroke(ui, path, at, zoom, stroke, faint);
    else vivid_draw_fill(ui, path, at, zoom, even, white);
}

static void view(Vivid *ui, const void *state) {
    (void)state;
    vivid_node(ui, VV_ROOT, (VividNode){.width = VV_FILL, .height = VV_FILL, .paint = paint});
}

static double now;

static void frame(Vivid *ui, float w, float h) {
    CHECK(vivid_frame(ui, w / density, h / density, density, now += 1));
}

static VividPath *shape(const VividPoint *points, size_t count, bool closed) {
    VividPath *p = vivid_path();
    vivid_path_polygon(p, points, count, closed);
    return p;
}

static unsigned edges;
static int difference(Vivid *ui) {
    static uint8_t mask[W * H];
    VvOutline lines = {0}, wide = {0};
    CHECK(vv_flatten(path, zoom * density, &lines));
    if (stroke > 0) vv_stroke_outline(&lines, stroke * zoom * density, &wide);
    int64_t work = INT64_MAX;
    CHECK(vv_coverage_within(stroke > 0 ? &wide : &lines, even, false, at.x * density,
        at.y * density, W, H, mask, &work));
    free(lines.points);
    free(wide.points);
    vv_raster(ui, pixels, W, H);
    int most = 0;
    for (unsigned i = 0; i < W * H; ++i) {
        const int d = abs(pixels[i * 4] - (stroke > 0 ? (mask[i] * 128 + 127) / 255 : mask[i]));
        most = most > d ? most : d;
        edges += mask[i] > 0 && mask[i] < 255;
    }
    return most;
}

static void look(Vivid *ui, const char *name) {
    static const VividPoint places[] = {{20, 20}, {-410, -460}, {-1000.25f, -970.5f}, {-1930.5f, -440.75f},
        {-2449, -2450}, {-4490, -30}, {-4950, -2950}, {-450, -5000}, {-40000, 0}};
    edges = 0;
    for (unsigned i = 0; i < sizeof(places) / sizeof(*places); ++i) {
        at = places[i];
        for (unsigned k = 0; k < 2; ++k) {
            frame(ui, W, H);
            const int d = difference(ui);
            if (d > 1) fprintf(stderr, "%s at %g %g differs by %d\n", name, (double)at.x, (double)at.y, d);
            CHECK(d <= 1 && !vivid_stats(ui).overflow && ui->instance_count <= 4);
        }
    }
    CHECK(edges > 200);
}

static void tiles(Vivid *ui) {
    static const VividPoint bent[] = {{0, 0}, {5000, 400}, {4700, 3000}, {1000, 900},
        {2400, 2500}, {200, 2900}};
    static const VividPoint across[] = {{0, 10}, {1500, 500}, {3000, 20}, {5000, 90}}, down[] = {{0, 0},
        {60, 2500}, {0, 6000}};
    path = shape(bent, 6, true);
    vivid_path_move(path, 400, 1000);
    vivid_path_cubic(path, 400, 100, 1800, 100, 1800, 1000);
    vivid_path_cubic(path, 1800, 1900, 400, 1900, 400, 1000);
    look(ui, "bent");
    even = true;
    look(ui, "even");
    for (density = 1.25f; density < 4; density += 0.65f) look(ui, "dense");
    density = 1;
    even = false;
    stroke = 31;
    look(ui, "outline");
    vivid_path_free(path);
    path = shape(across, 4, false);
    stroke = 3;
    look(ui, "across");
    density = 1.5f;
    look(ui, "across, dense");
    density = 1;
    vivid_path_free(path);
    path = shape(down, 3, false);
    look(ui, "down");
    vivid_path_free(path);
    stroke = 0;
}

static void gradient(Vivid *ui) {
    static const VividPoint box[] = {{0, 0}, {5000, 0}, {5000, 3000}, {0, 3000}};
    path = shape(box, 4, true);
    brushed = true;
    for (float x = 0; x < 4800; x += 170) {
        at = (VividPoint){-x, -455};
        frame(ui, W, H);
        vv_raster(ui, pixels, W, H);
        bool right = true;
        for (unsigned i = 0; i < W; ++i) {
            const uint8_t *p = pixels + (60 * W + i) * 4;
            const float part = (x + (float)i + 0.5f) / 5000;
            right = right && fabsf((float)p[0] - 255 * (1 - part)) <= 1.5f &&
                fabsf((float)p[2] - 255 * part) <= 1.5f;
        }
        CHECK(right && !vivid_stats(ui).overflow);
    }
    brushed = false;
    vivid_path_free(path);
}

static void bounded(void) {
    static const VividPoint box[] = {{0, 0}, {900000, 0}, {900000, 900000}, {0, 900000}};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .clear = {0, 0, 0, 1}}, NULL);
    path = shape(box, 4, true);
    for (unsigned i = 0; i < 20; ++i) {
        at = (VividPoint){(float)i * -40000 - 50, (float)i * -30000 - 50};
        frame(ui, 2000, 1500);
        CHECK(!vivid_stats(ui).overflow && ui->instance_count >= 12 && ui->instance_count <= 20);
    }
    CHECK(ui->hub->textures[VV_MASKS].width <= 1024);
    at = (VividPoint){-899900, -899950};
    frame(ui, W, H);
    CHECK(difference(ui) == 0 && pixels[(49 * W + 99) * 4] == 255 && !pixels[(49 * W + 100) * 4] &&
        !pixels[(50 * W + 99) * 4]);
    zoom = 100;
    for (unsigned i = 0; i < 3; ++i) {
        frame(ui, W, H);
        CHECK(vivid_stats(ui).overflow && !ui->instance_count);
    }
    zoom = 1;
    vivid_path_free(path);

    path = vivid_path();
    for (unsigned i = 0; i < 40; ++i) {
        vivid_path_move(path, 0, (float)i * 150);
        vivid_path_line(path, 6000, (float)i * 150 + 75);
    }
    at = (VividPoint){0, 0};
    stroke = 5;
    for (unsigned i = 0; i < 3; ++i) {
        frame(ui, 6000, 6000);
        CHECK(vivid_stats(ui).overflow && ui->instance_count > 40);
        CHECK(ui->hub->textures[VV_MASKS].width <= VV_ATLAS_MAX);
    }
    frame(ui, W, H);
    CHECK(difference(ui) <= 1 && !vivid_stats(ui).overflow);
    stroke = 0;
    vivid_path_free(path);
    vivid_destroy(ui);
}

static void empty(Vivid *ui, VividRect bounds, void *context) {
    (void)bounds;
    const unsigned *first = context;
    for (unsigned i = 0; i < 20000; ++i)
        vivid_draw_fill(ui, path, (VividPoint){(float)(*first + i) / 200000, 0}, 1, false, white);
}

static void many(Vivid *ui, const void *state) {
    vivid_node(ui, VV_ROOT, (VividNode){.width = 9, .height = 9, .paint = empty,
        .paint_context = (void *)(uintptr_t)state});
}

static void counted(void) {
    static const VividPoint line[] = {{0, 0}, {9, 0}};
    unsigned first = 0;
    Vivid *ui = vivid_create(&(VividApp){.view = many}, &first);
    path = shape(line, 2, false);
    for (; first < 200000; first += 20000) {
        frame(ui, W, H);
        CHECK(ui->hub->sprite_count <= 131072 && !vivid_stats(ui).overflow);
    }
    vivid_path_free(path);
    vivid_destroy(ui);
}

int main(void) {
    Vivid *ui = vivid_create(&(VividApp){.view = view, .clear = {0, 0, 0, 1}}, NULL);
    CHECK(ui != NULL);
    if (!ui) return REPORT("mask");
    tiles(ui);
    gradient(ui);
    vivid_destroy(ui);
    bounded();
    counted();
    return REPORT("mask");
}
