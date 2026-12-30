#include "check.h"
#include <vivid/layout.h>
#include "../src/internal.h"

static void (*scene)(Vivid *ui);
static void view(Vivid *ui, const void *state) { (void)state; scene(ui); }

#define N(parent, ...) VV_NODE(ui, parent, __VA_ARGS__)
#define BOX(ui, name, X, Y, W, H) \
    do { const VividRect r = rect_of(ui, name); NEAR(r.x, X); NEAR(r.y, Y); NEAR(r.w, W); NEAR(r.h, H); } while (0)

static void draw(Vivid *ui, void (*next)(Vivid *), float w, float h) {
    static double time;
    scene = next;
    CHECK(vivid_frame(ui, w, h, 1, time += 1));
}

static void grow(Vivid *ui) {
    const VividId row = N(VV_ROOT, .flow = VV_ROW, .width = 400, .height = 50, .gap = 10);
    N(row, .key = "a", .width = 90, .height = 20);
    N(row, .key = "b", .width = VV_FILL, .height = VV_FILL);
    N(row, .key = "c", .width = VV_FLEX(2), .max_width = 100, .height = 20, .self = VV_SELF_CENTER);
}

static void shrink(Vivid *ui) {
    const VividId row = N(VV_ROOT, .flow = VV_ROW, .width = 300, .height = 50);
    N(row, .key = "a", .width = 200, .height = 20);
    N(row, .key = "b", .width = 200, .height = 20, .rigid = true);
}

static void wrap(Vivid *ui) {
    const VividId row = N(VV_ROOT, .key = "row", .flow = VV_ROW, .width = 100, .wrap = true, .gap = 10,
        .self = VV_SELF_START);
    for (unsigned i = 0; i < 5; ++i) N(row, .id = vivid_indexkey(9, i), .width = 40, .height = 20);
}

static void push(Vivid *ui) {
    const VividId row = N(VV_ROOT, .flow = VV_ROW, .width = 200, .height = 20, .align = VV_STRETCH);
    N(row, .key = "a", .width = 20);
    N(row, .key = "b", .width = 30, .margin = {.left = VV_PUSH});
}

static void justify(Vivid *ui) {
    const VividId row = N(VV_ROOT, .flow = VV_ROW, .width = 200, .height = 20, .align = VV_STRETCH,
        .justify = VV_BETWEEN);
    N(row, .key = "a", .width = 20);
    N(row, .key = "b", .width = 20);
    N(row, .key = "c", .width = 20);
}

static void grid(Vivid *ui) {
    static const float tracks[] = {50, VV_FILL, VV_FLEX(3)};
    const VividId g = N(VV_ROOT, .flow = VV_GRID, .columns = 3, .tracks = tracks, .width = 270, .gap = 10);
    N(g, .key = "a", .height = 20);
    N(g, .key = "b", .height = 30, .column_span = 2);
    N(g, .key = "c", .height = 20, .column = 3);
    N(g, .key = "d", .height = 20, .row = 1, .column = 9);
}

static void percent(Vivid *ui) {
    const VividId box = N(VV_ROOT, .width = 200, .height = 100, .pad = {.left = 10, .right = 30});
    N(box, .key = "half", .width_fraction = 0.5f, .height_fraction = 0.25f);
    N(box, .key = "wide", .width = 80, .aspect = 2);
}

static void layers(Vivid *ui) {
    const VividId clip = N(VV_ROOT, .width = 100, .height = 40, .clip = true);
    const VividId anchor = N(clip, .key = "anchor", .width = 60, .height = 20);
    N(anchor, .key = "menu", .layer = 1, .anchor = VV_BELOW_START, .anchor_gap = 4,
        .width = 120, .height = 50);
    N(VV_ROOT, .key = "low", .absolute = true, .x = 0, .y = 280, .width = 60, .height = 20);
    N(VV_ROOT, .key = "flip", .layer = 2, .anchor = VV_BELOW_START, .anchor_to = vivid_key("low"),
        .width = 50, .height = 50);
    N(VV_ROOT, .key = "modal", .layer = 3, .anchor = VV_CENTERED, .width = 100, .height = 100);
    N(VV_ROOT, .key = "point", .layer = 4, .anchor = VV_AT_POINT, .x = 390, .y = 10,
        .width = 50, .height = 20);
}

static void text(Vivid *ui) {
    const VividId box = N(VV_ROOT, .width = 100);
    VV_TEXT(ui, box, "several words that need more than one line", .key = "wrapped", .wrap = true,
        .ink = VV_COLOR(0xffffff));
    VV_TEXT(ui, box, "several words that need more than one line", .key = "two", .max_lines = 2,
        .ellipsis = true, .ink = VV_COLOR(0xffffff));
    VV_TEXT(ui, box, "", .key = "empty", .ink = VV_COLOR(0xffffff));
}

static void backwards(Vivid *ui) {
    const VividId row = N(VV_ROOT, .flow = VV_ROW, .width = 100, .height = 100, .wrap_reverse = true,
        .gap = 10, .align = VV_START, .lines = VV_START);
    N(row, .key = "a", .width = 40, .height = 30);
    N(row, .key = "b", .width = 40, .height = 10);
    N(row, .key = "c", .width = 40, .height = 20, .self = VV_SELF_END);
    N(row, .key = "d", .width = 40, .height = 30);
    const VividId column = N(VV_ROOT, .width = 100, .height = 50, .wrap_reverse = true,
        .align = VV_START, .lines = VV_START);
    N(column, .key = "e", .width = 20, .height = 30);
    N(column, .key = "f", .width = 20, .height = 30);
    const VividId loose = N(VV_ROOT, .key = "loose", .flow = VV_ROW, .width = 50,
        .wrap_reverse = true, .align = VV_STRETCH);
    N(loose, .key = "g", .width = 40, .height = 20);
    N(loose, .key = "h", .width = 40, .height = 30);
    const VividId none = N(VV_ROOT, .flow = VV_ROW, .width = 100, .wrap_reverse = true, .align = VV_BASELINE);
    VV_TEXT(ui, none, "a", .key = "small", .font_size = 10, .ink = VV_COLOR(0xffffff));
    VV_TEXT(ui, none, "a", .key = "large", .font_size = 30, .ink = VV_COLOR(0xffffff));
}

static void sides(Vivid *ui) {
    const VividId row = N(VV_ROOT, .flow = VV_ROW, .gap = 150);
    const VividId box = N(row, .width = 50, .height = 50, .clip_x = true);
    N(box, .key = "out", .role = VV_BUTTON, .absolute = true, .rigid = true, .x = 25, .y = 25, .width = 100,
        .height = 100, .action = 1);
    const VividId list = N(row, .key = "list", .role = VV_SCROLL, .clip_y = true, .width = 50,
        .height = 50, .scroll = 30);
    N(list, .key = "row", .role = VV_BUTTON, .width = 50, .height = 200, .rigid = true,
        .shift = {-20, 0}, .action = 2);
}

static bool hits(const Vivid *ui, float x, float y, const char *key) {
    return ui->nodes[vv_hit(ui, x, y)].key == vivid_key(key);
}

static VividImage image;
static void picture(Vivid *ui) {
    static const uint8_t pixels[40 * 20 * 4];
    image = vivid_image(ui, vivid_key("image"), 40, 20, pixels, 160);
    const VividId box = N(VV_ROOT, .width = 200, .height = 200);
    N(box, .key = "own", .image = image);
    N(box, .key = "wide", .image = image, .width = 80);
    N(box, .key = "tall", .image = image, .height = 40);
    N(box, .key = "both", .image = image, .width = 30, .height = 30);
    N(box, .key = "pad", .image = image, .padding = 5);
}

static VividNode limit;
static void limited(Vivid *ui) {
    static const uint8_t pixels[40 * 20 * 4];
    static const VividFlow flows[] = {VV_COLUMN, VV_ROW, VV_OVERLAY, VV_GRID};
    const VividId page = N(VV_ROOT, .width = 300, .height = 300);
    limit.image = vivid_image(ui, vivid_key("image"), 40, 20, pixels, 160);
    for (unsigned i = 0; i < 6; ++i) {
        const VividId box = N(page, .flow = flows[i % 4], .columns = i == 3 ? 1 : 0,
            .width = 200, .height = 48);
        limit.id = vivid_indexkey(7, i);
        limit.absolute = i == 4;
        limit.layer = i == 5;
        vivid_node(ui, box, limit);
    }
}

static VividRect limited_at(const Vivid *ui, unsigned i) {
    VividRect r = {0};
    CHECK(vivid_rect(ui, vivid_indexkey(7, i), &r));
    return r;
}

static void narrow(Vivid *ui) {
    const VividId fixed = N(VV_ROOT, .flow = VV_ROW, .wrap = true, .width = 100, .height = 50, .gap = 8);
    N(fixed, .key = "none", .height = 20);
    N(fixed, .key = "all", .width = 100, .height = 20);
    const VividId shared = N(VV_ROOT, .flow = VV_ROW, .wrap = true, .width = 100, .height = 50, .gap = 8,
        .align = VV_STRETCH, .lines = VV_STRETCH);
    N(shared, .key = "empty");
    N(shared, .key = "full", .width = 100);
}

static void cells(Vivid *ui) {
    const VividId g = N(VV_ROOT, .flow = VV_GRID, .columns = 2, .width = 200);
    N(g, .key = "a", .height = 20, .margin = {1, 2, 3, 4});
    N(g, .key = "b", .height = 40, .max_width = 50, .margin.left = VV_PUSH);
}

static unsigned ran;
static VividId closed(Vivid *ui, VividId parent) { (void)ui; (void)parent; return VV_NONE; }
static void nothing(Vivid *ui) {
    const VividId parent = VV_ROOT;
    Column(.key = "outer", .width = 10, .height = 10) {
        VV_INSIDE(closed(ui, parent)) { ran++; }
    }
    CHECK(vivid_node(ui, VV_NONE, (VividNode){0}) == VV_NONE);
}

static void deep(Vivid *ui) {
    VividId id = VV_ROOT;
    for (unsigned i = 0; i < 500; ++i) id = N(id, .width = VV_FILL);
    CHECK(id == VV_NONE);
}

static void strange(Vivid *ui) {
    const VividId row = N(VV_ROOT, .flow = VV_ROW, .width = NAN, .height = -INFINITY,
        .gap = NAN, .padding = INFINITY);
    N(row, .width = INFINITY, .height = NAN, .radius = NAN, .fill = VV_COLOR(0xffffff));
    VV_TEXT(ui, row, "x", .font_size = NAN, .ink = VV_COLOR(0xffffff));
    VV_TEXT(ui, row, "x", .font_size = 1e30f, .ink = VV_COLOR(0xffffff));
    const VividId g = N(VV_ROOT, .flow = VV_GRID, .columns = UINT32_MAX, .rows = UINT32_MAX);
    N(g, .column = UINT32_MAX, .row = UINT32_MAX, .column_span = UINT32_MAX, .row_span = UINT32_MAX);
    N(VV_ROOT, .absolute = true, .x = NAN, .y = INFINITY, .width = 1, .height = 1,
        .fill = VV_COLOR(0xffffff), .shadow = NAN);
}

static unsigned asked;
static VividSize tiles(Vivid *ui, VividSize room, void *context) {
    const unsigned count = *(const unsigned *)context;
    asked++;
    CHECK(room.w >= 0 && vivid_node(ui, VV_ROOT, (VividNode){.width = 9}) == VV_NONE);
    const unsigned most = room.w < 20 ? 1 : room.w >= 20.0f * (float)count ? count : (unsigned)(room.w / 20);
    return (VividSize){20 * (float)most, 20 * (float)((count + most - 1) / most)};
}

static VividSize wrong(Vivid *ui, VividSize room, void *context) {
    (void)ui; (void)room; (void)context;
    return (VividSize){NAN, -INFINITY};
}

static VividSize vast(Vivid *ui, VividSize room, void *context) {
    (void)ui; (void)room; (void)context;
    return (VividSize){INFINITY, 3e38f};
}

static unsigned ten = 10;

static void huge(Vivid *ui) {
    const VividId row = N(VV_ROOT, .key = "row", .flow = VV_ROW, .self = VV_SELF_START);
    for (unsigned i = 0; i < 9; ++i) N(row, .id = vivid_indexkey(4, i), .rigid = true, .measure = vast);
}

static void own(Vivid *ui) {
    N(VV_ROOT, .key = "free", .measure = tiles, .paint_context = &ten, .self = VV_SELF_START);
    N(VV_ROOT, .key = "tight", .width = 90, .padding = 5, .measure = tiles, .paint_context = &ten);
    N(VV_ROOT, .key = "set", .width = 50, .height = 10, .measure = tiles, .paint_context = &ten);
    N(VV_ROOT, .key = "wrong", .width = 30, .measure = wrong);
    const VividId row = N(VV_ROOT, .flow = VV_ROW, .width = 100, .align = VV_START);
    N(row, .key = "beside", .measure = tiles, .paint_context = &ten);
    N(row, .key = "fixed", .width = 40, .height = 20, .rigid = true);
    const VividId thin = N(VV_ROOT, .flow = VV_ROW, .width = 30, .align = VV_START);
    N(thin, .key = "least", .measure = tiles, .paint_context = &ten);
    N(thin, .key = "more", .width = 25, .height = 20, .rigid = true);
}

int main(void) {
    Vivid *ui = vivid_create(&(VividApp){.view = view}, NULL);
    CHECK(ui != NULL);
    draw(ui, grow, 500, 300);
    BOX(ui, "a", 0, 0, 90, 20);
    BOX(ui, "b", 100, 0, 190, 50);
    BOX(ui, "c", 300, 15, 100, 20);
    draw(ui, shrink, 500, 300);
    BOX(ui, "a", 0, 0, 100, 20);
    BOX(ui, "b", 100, 0, 200, 20);
    draw(ui, wrap, 500, 300);
    BOX(ui, "row", 0, 0, 100, 80);
    draw(ui, push, 500, 300);
    BOX(ui, "b", 170, 0, 30, 20);
    draw(ui, justify, 500, 300);
    BOX(ui, "b", 90, 0, 20, 20);
    BOX(ui, "c", 180, 0, 20, 20);
    draw(ui, grid, 500, 300);
    BOX(ui, "a", 0, 0, 50, 30);
    BOX(ui, "b", 60, 0, 210, 30);
    draw(ui, percent, 500, 300);
    BOX(ui, "half", 10, 0, 80, 25);
    BOX(ui, "wide", 10, 25, 80, 40);
    draw(ui, layers, 400, 300);
    BOX(ui, "menu", 0, 24, 120, 50);
    BOX(ui, "flip", 0, 230, 50, 50);
    BOX(ui, "modal", 150, 100, 100, 100);
    CHECK(rect_of(ui, "point").x + 50 <= 400);
    draw(ui, text, 400, 300);
    CHECK(rect_of(ui, "wrapped").h > rect_of(ui, "two").h);
    NEAR(rect_of(ui, "two").h, 35);
    NEAR(rect_of(ui, "empty").h, 17.5);
    draw(ui, backwards, 500, 400);
    BOX(ui, "a", 0, 70, 40, 30);
    BOX(ui, "b", 50, 90, 40, 10);
    BOX(ui, "c", 0, 30, 40, 20);
    BOX(ui, "d", 50, 30, 40, 30);
    BOX(ui, "e", 80, 100, 20, 30);
    BOX(ui, "f", 60, 100, 20, 30);
    BOX(ui, "loose", 0, 150, 50, 50);
    BOX(ui, "g", 0, 180, 40, 20);
    BOX(ui, "h", 0, 150, 40, 30);
    CHECK(rect_of(ui, "small").y > rect_of(ui, "large").y);
    NEAR(rect_of(ui, "large").y, 200);
    draw(ui, sides, 400, 300);
    CHECK(hits(ui, 40, 100, "out") && !hits(ui, 60, 40, "out"));
    CHECK(hits(ui, 190, 40, "row") && !hits(ui, 210, 60, "row"));
    BOX(ui, "row", 180, -30, 50, 200);
    draw(ui, picture, 400, 300);
    BOX(ui, "own", 0, 0, 40, 20);
    BOX(ui, "wide", 0, 20, 80, 40);
    BOX(ui, "tall", 0, 60, 80, 40);
    BOX(ui, "both", 0, 100, 30, 30);
    BOX(ui, "pad", 0, 130, 50, 25);
    for (unsigned i = 0; i < 6; ++i) {
        limit = (VividNode){.max_height = 10};
        draw(ui, limited, 400, 300);
        NEAR(limited_at(ui, i).h, 10);
        limit = (VividNode){.min_height = 30};
        draw(ui, limited, 400, 300);
        NEAR(limited_at(ui, i).h, i == 3 ? 100 : 30);
        limit = (VividNode){.max_width = 30};
        draw(ui, limited, 400, 300);
        NEAR(limited_at(ui, i).w, 30);
        NEAR(limited_at(ui, i).h, 15);
        limit = (VividNode){.max_width = 30, .max_height = 10};
        draw(ui, limited, 400, 300);
        NEAR(limited_at(ui, i).w, 30);
        NEAR(limited_at(ui, i).h, 10);
    }
    draw(ui, narrow, 400, 300);
    BOX(ui, "none", 0, 0, 0, 20);
    BOX(ui, "all", 0, 28, 100, 20);
    BOX(ui, "empty", 0, 50, 0, 21);
    BOX(ui, "full", 0, 79, 100, 21);
    draw(ui, cells, 400, 300);
    BOX(ui, "a", 4, 1, 94, 36);
    BOX(ui, "b", 150, 0, 50, 40);
    draw(ui, nothing, 400, 300);
    CHECK(!ran && !vivid_stats(ui).overflow);
    draw(ui, deep, 400, 300);
    CHECK(vivid_stats(ui).overflow);
    draw(ui, strange, 400, 300);
    draw(ui, own, 400, 900);
    BOX(ui, "free", 0, 0, 200, 20);
    BOX(ui, "tight", 0, 20, 90, 70);
    BOX(ui, "set", 0, 90, 50, 10);
    BOX(ui, "wrong", 0, 100, 30, 0);
    BOX(ui, "beside", 0, 100, 60, 80);
    BOX(ui, "fixed", 60, 100, 40, 20);
    BOX(ui, "least", 0, 180, 20, 200);
    CHECK(asked && asked < 40);
    draw(ui, huge, 400, 300);
    CHECK(isfinite(rect_of(ui, "row").w) && isfinite(rect_of(ui, "row").h));
    vivid_destroy(ui);
    return REPORT("layout");
}
