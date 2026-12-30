#include "check.h"
#include <vivid/layout.h>

#include <time.h>

static void (*scene)(Vivid *ui);
static void view(Vivid *ui, const void *state) { (void)state; scene(ui); }

#define N(parent, ...) VV_NODE(ui, parent, __VA_ARGS__)
#define SHARE(...) &(VividShare){__VA_ARGS__}
#define BOX(ui, name, X, Y, W, H) \
    do { const VividRect r = rect_of(ui, name); NEAR(r.x, X); NEAR(r.y, Y); NEAR(r.w, W); NEAR(r.h, H); } while (0)

static void draw(Vivid *ui, void (*next)(Vivid *)) {
    static double now;
    scene = next;
    CHECK(vivid_frame(ui, 400, 300, 1, now += 1));
}

static void edges(Vivid *ui) {
    const VividId box = N(VV_ROOT, .width = 220, .height = 200, .padding = 10, .align = VV_STRETCH);
    const VividId pad = N(box, .key = "pad", .align = VV_STRETCH,
        .share = SHARE(.padding = 0.1f, .pad.left = 0.05f));
    N(pad, .key = "in", .height = 20);
    N(box, .key = "margin", .height = 10, .margin.left = 5,
        .share = SHARE(.margin = {.top = 0.1f, .left = 0.2f}));
    N(box, .key = "float", .absolute = true, .width = 30, .height = 10,
        .share = SHARE(.margin = {.left = 0.5f, .top = 0.25f}));
}

static void limits(Vivid *ui) {
    const VividId box = N(VV_ROOT, .width = 200, .height = 100, .align = VV_STRETCH);
    N(box, .key = "most", .height = 10, .share = SHARE(.max_width = 0.5f));
    N(box, .key = "both", .height = 10, .max_width = 60, .share = SHARE(.max_width = 0.5f));
    N(box, .key = "least", .width = 10, .height = 10, .min_width = 20, .share = SHARE(.min_width = 0.25f));
    N(box, .key = "tall", .height = 10, .share = SHARE(.min_height = 0.3f));
    N(box, .key = "flat", .height = 90, .rigid = true, .share = SHARE(.max_height = 0.2f));
}

static void gaps(Vivid *ui) {
    const VividId row = N(VV_ROOT, .flow = VV_ROW, .width = 200, .height = 10, .share = SHARE(.gap = 0.1f));
    N(row, .key = "a", .width = 10, .height = 10);
    N(row, .key = "b", .width = 10, .height = 10);
    const VividId column = N(VV_ROOT, .width = 50, .height = 100, .gap = 5, .align = VV_STRETCH,
        .share = SHARE(.row_gap = 0.2f));
    N(column, .height = 10);
    N(column, .key = "c", .height = 10);
    const VividId loose = N(VV_ROOT, .key = "loose", .width = 50, .share = SHARE(.row_gap = 0.2f));
    N(loose, .height = 10);
    N(loose, .height = 10);
}

static void basis(Vivid *ui) {
    const VividId row = N(VV_ROOT, .flow = VV_ROW, .width = 200, .height = 10, .align = VV_STRETCH);
    N(row, .key = "a", .width = 10, .share = SHARE(.basis = 0.25f));
    N(row, .key = "b", .grow = 1, .share = SHARE(.basis = 0.5f));
    const VividId tight = N(VV_ROOT, .flow = VV_ROW, .width = 200, .height = 10, .align = VV_STRETCH);
    N(tight, .key = "c", .share = SHARE(.basis = 0.75f));
    N(tight, .key = "d", .share = SHARE(.basis = 0.75f));
    const VividId column = N(VV_ROOT, .width = 100, .height = 100, .align = VV_STRETCH);
    N(column, .key = "e", .share = SHARE(.basis = 0.3f));
    const VividId loose = N(VV_ROOT, .key = "loose", .width = 100, .align = VV_STRETCH);
    N(loose, .height = 10, .share = SHARE(.basis = 0.3f));
}

static void content(Vivid *ui) {
    const VividId outer = N(VV_ROOT, .key = "outer", .self = VV_SELF_START, .align = VV_STRETCH);
    const VividId pad = N(outer, .key = "pad", .align = VV_STRETCH, .share = SHARE(.padding = 0.1f));
    N(pad, .key = "in", .min_width = 100, .height = 20);
    const VividId tall = N(VV_ROOT, .key = "tall", .width = 50, .align = VV_STRETCH);
    N(tall, .height = 20, .share = SHARE(.min_height = 0.9f, .max_height = 0.1f));
}

static void cells(Vivid *ui) {
    const VividId grid = N(VV_ROOT, .flow = VV_GRID, .columns = 2, .width = 200,
        .share = SHARE(.column_gap = 0.1f));
    const VividId a = N(grid, .key = "a", .align = VV_STRETCH, .share = SHARE(.pad.left = 0.5f));
    N(a, .key = "in", .height = 20);
    N(grid, .key = "b", .share = SHARE(.max_height = 0.5f));
    N(grid, .key = "c", .height = 10, .margin = {5, 6, 7, 8});
}

static void window(Vivid *ui) {
    N(VV_ROOT, .key = "layer", .layer = 1, .anchor = VV_CENTERED, .width = 1000, .height = 1000,
      .share = SHARE(.max_width = 0.5f, .max_height = 0.5f));
}

static void deep(Vivid *ui) {
    VividId at = N(VV_ROOT, .key = "top", .self = VV_SELF_START, .align = VV_STRETCH);
    for (unsigned i = 0; i < 60; ++i)
        at = N(at, .flow = i & 1 ? VV_ROW : VV_COLUMN, .align = VV_STRETCH,
            .share = SHARE(.pad.left = 0.01f, .min_width = 0.5f));
    VV_TEXT(ui, at, "some words at the end of a deep tree", .wrap = true, .ink = VV_COLOR(0xffffff));
}

static void strange(Vivid *ui) {
    const VividId box = N(VV_ROOT, .key = "box", .width = 100, .height = 100,
        .share = SHARE(.gap = NAN, .padding = INFINITY));
    N(box, .key = "a", .share = SHARE(.padding = -1, .margin = {NAN, 1e30f, -1e30f, 0},
        .max_width = -1, .basis = NAN));
    N(box, .width = 10, .height = 10, .share = SHARE(.min_width = 1e30f, .min_height = INFINITY));
}

int main(void) {
    Vivid *ui = vivid_create(&(VividApp){.view = view}, NULL);
    CHECK(ui != NULL);
    if (!ui) return REPORT("share");
    draw(ui, edges);
    BOX(ui, "pad", 10, 10, 200, 60);
    BOX(ui, "in", 40, 30, 150, 20);
    BOX(ui, "margin", 55, 90, 155, 10);
    BOX(ui, "float", 110, 60, 30, 10);
    draw(ui, limits);
    BOX(ui, "most", 0, 0, 100, 10);
    BOX(ui, "both", 0, 10, 60, 10);
    BOX(ui, "least", 0, 20, 50, 10);
    BOX(ui, "tall", 0, 30, 200, 30);
    BOX(ui, "flat", 0, 60, 200, 20);
    draw(ui, gaps);
    BOX(ui, "b", 30, 0, 10, 10);
    BOX(ui, "c", 0, 45, 50, 10);
    BOX(ui, "loose", 0, 110, 50, 20);
    draw(ui, basis);
    BOX(ui, "a", 0, 0, 50, 10);
    BOX(ui, "b", 50, 0, 150, 10);
    BOX(ui, "c", 0, 10, 100, 10);
    BOX(ui, "d", 100, 10, 100, 10);
    BOX(ui, "e", 0, 20, 100, 30);
    BOX(ui, "loose", 0, 120, 100, 10);
    draw(ui, content);
    BOX(ui, "outer", 0, 0, 100, 40);
    BOX(ui, "pad", 0, 0, 100, 40);
    CHECK(rect_of(ui, "in").x == 10 && rect_of(ui, "in").y == 10);
    BOX(ui, "tall", 0, 40, 50, 20);
    draw(ui, cells);
    BOX(ui, "a", 0, 0, 90, 20);
    BOX(ui, "in", 45, 0, 45, 20);
    BOX(ui, "b", 110, 0, 90, 10);
    BOX(ui, "c", 8, 25, 76, 10);
    draw(ui, window);
    BOX(ui, "layer", 100, 75, 200, 150);
    const clock_t start = clock();
    draw(ui, deep);
    CHECK((double)(clock() - start) / CLOCKS_PER_SEC < 2);
    CHECK(rect_of(ui, "top").w > 50 && rect_of(ui, "top").h > 10 && !vivid_stats(ui).overflow);
    draw(ui, strange);
    const VividRect a = rect_of(ui, "a");
    CHECK(isfinite(a.x) && isfinite(a.y) && isfinite(a.w) && isfinite(a.h) && a.w >= 0 && a.h >= 0);
    BOX(ui, "box", 0, 0, 100, 100);
    vivid_destroy(ui);
    return REPORT("share");
}
