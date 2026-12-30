#include "check.h"
#include "../src/internal.h"

enum { W = 200, H = 100 };
static const VividColor red = {1, 0, 0, 1}, blue = {0, 0, 1, 1}, white = {1, 1, 1, 1};
static void (*scene)(Vivid *ui), (*canvas)(Vivid *ui);
static uint8_t pixels[W * H * 4];

static void paint(Vivid *ui, VividRect bounds, void *context) { (void)bounds; (void)context; canvas(ui); }

static void view(Vivid *ui, const void *state) {
    (void)state;
    if (scene) scene(ui);
    else vivid_node(ui, VV_ROOT, (VividNode){.width = W, .height = H, .paint = paint});
}

static void draw(Vivid *ui, void (*nodes)(Vivid *), void (*drawing)(Vivid *)) {
    static double now;
    scene = nodes;
    canvas = drawing;
    CHECK(vivid_frame(ui, W, H, 1, now += 1));
    vv_raster(ui, pixels, W, H);
}

static bool shows(unsigned x, unsigned y, int r, int g, int b) {
    const uint8_t *p = pixels + (y * W + x) * 4;
    const bool ok = abs(p[0] - r) < 4 && abs(p[1] - g) < 4 && abs(p[2] - b) < 4;
    if (!ok) fprintf(stderr, "%u %u is %d %d %d\n", x, y, p[0], p[1], p[2]);
    return ok;
}

static void gradients(Vivid *ui) {
    const VividQuad quad = {.rect = {0, 0, 100, 10}, .fill = red, .gradient = blue,
        .gradient_angle = 90, .use_gradient = true};
    VividQuad q = quad;
    vivid_draw_quad(ui, q);
    q.rect.y = 10; q.gradient_start = 0.25f; q.gradient_end = 0.75f;
    vivid_draw_quad(ui, q);
    q.rect.y = 20; q.gradient_start = 0.75f; q.gradient_end = 0.25f;
    vivid_draw_quad(ui, q);
    q.rect.y = 30; q.gradient_start = q.gradient_end = 0.5f;
    vivid_draw_quad(ui, q);
    q = quad; q.rect.y = 40; q.oklab = true;
    vivid_draw_quad(ui, q);
    q.rect.y = 50; q.gradient = (VividColor){0, 0, 1, 0};
    vivid_draw_quad(ui, q);
}

static void node_gradient(Vivid *ui) {
    const VividLook look = {.gradient_start = 0.25f, .gradient_end = 0.75f, .oklab = true};
    vivid_node(ui, VV_ROOT, (VividNode){.width = 100, .height = 10, .fill = red, .gradient = blue,
        .gradient_angle = 90, .use_gradient = true, .look = &look});
}

static void stripes(Vivid *ui) {
    vivid_draw_quad(ui, (VividQuad){.rect = {0, 0, W, 20}, .fill = white, .hatch = 4});
    vivid_draw_quad(ui, (VividQuad){.rect = {0, 20, W, 20}, .fill = white, .hatch = 4, .hatch_gap = 24});
}

static void strange(Vivid *ui) {
    const float bad[] = {NAN, INFINITY, -INFINITY, 1e38f, -1e38f, 1e-38f};
    for (unsigned i = 0; i < 6; ++i) for (unsigned k = 0; k < 6; ++k)
        vivid_draw_quad(ui, (VividQuad){.rect = {(float)i, 0, 100, 10}, .fill = red, .gradient = blue,
            .use_gradient = true, .gradient_angle = bad[k], .gradient_start = bad[i], .gradient_end = bad[k],
            .oklab = k & 1, .hatch = bad[i], .hatch_gap = bad[k]});
    VividPath *p = vivid_path();
    vivid_path_polygon(p, (VividPoint[]){{0, 0}, {40, 0}, {0, 1}}, 3, true);
    for (unsigned i = 0; i < 6; ++i) for (unsigned k = 0; k < 6; ++k)
        vivid_draw_path(ui, p, (VividPathStyle){.width = bad[i], .miter = bad[k], .fill = red,
            .gradient = blue, .use_gradient = true, .area = {bad[i], bad[k], bad[k], bad[i]}, .hatch = bad[k],
            .dashes = &bad[k], .dash_count = 1, .dash_offset = bad[i]});
    vivid_path_free(p);
}

static VividPath *square(float x, float y, float w, float h) {
    VividPath *p = vivid_path();
    vivid_path_polygon(p, (VividPoint[]){{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}}, 4, true);
    return p;
}

static void box(Vivid *ui) {
    vivid_draw_quad(ui, (VividQuad){.rect = {10, 10, 160, 40}, .fill = red, .gradient = blue,
        .gradient_angle = 30, .use_gradient = true, .gradient_start = 0.2f, .gradient_end = 0.9f,
        .oklab = true, .hatch = 3, .hatch_gap = 5});
}

static void filled(Vivid *ui) {
    VividPath *path = square(0, 0, 80, 20);
    vivid_draw_path(ui, path, (VividPathStyle){.at = {10, 10}, .scale = 2, .fill = red, .gradient = blue,
        .gradient_angle = 30, .use_gradient = true, .gradient_start = 0.2f, .gradient_end = 0.9f,
        .oklab = true, .hatch = 3, .hatch_gap = 5});
    vivid_draw_path(ui, path, (VividPathStyle){.at = {0, 80}, .fill = red, .gradient = blue,
        .gradient_angle = 90, .use_gradient = true, .area = {0, 0, W, H}});
    vivid_path_free(path);
}

static void shadowed(Vivid *ui) {
    const VividShadow list[] = {{.x = 20, .color = red}, {.x = 40, .y = 10, .color = blue},
        {.x = NAN, .color = white}, {.x = -20, .spread = 5, .blur = 10, .color = white},
        {.spread = -100, .color = white}};
    const VividLook look = {.shadows = list, .shadow_count = 5};
    vivid_node(ui, VV_ROOT, (VividNode){.absolute = true, .x = 60, .y = 20, .width = 40, .height = 40,
                                        .fill = {0, 1, 0, 1}, .look = &look});
}

static void many(Vivid *ui) {
    static VividShadow list[1000];
    for (unsigned i = 0; i < 1000; ++i) list[i] = (VividShadow){.x = 1, .color = red};
    const VividLook look = {.shadows = list, .shadow_count = 1000};
    vivid_node(ui, VV_ROOT, (VividNode){.width = 40, .height = 40, .look = &look});
}

static void borders(Vivid *ui) {
    vivid_draw_quad(ui, (VividQuad){.rect = {0, 0, 100, 100}, .fill = red, .outline = white, .radius = 40,
        .borders = {20, 0, 0, 0}});
    vivid_draw_quad(ui, (VividQuad){.rect = {100, 0, 100, 100}, .fill = red, .outline = white, .radius = 40,
        .borders = {20, 10, 5, 0}});
}

static void dashed(Vivid *ui) {
    vivid_draw_quad(ui, (VividQuad){.rect = {0, 0, 100, 100}, .outline = white, .radius = 50,
        .border = 4, .dashed = true});
    vivid_draw_quad(ui, (VividQuad){.rect = {110, 3, 81, 57}, .outline = white, .border = 2, .dashed = true});
    vivid_draw_quad(ui, (VividQuad){.rect = {110, 70, 81, 2}, .outline = white,
        .borders.top = 1, .dashed = true});
}

static unsigned walk(float cx, float cy, float radius, int *shortest, int *longest) {
    unsigned dashes = 0;
    int run = 0;
    bool last = false, counted = false;
    *shortest = 720;
    *longest = 0;
    for (int i = 0; i < 720; ++i) {
        const float a = (float)i * 3.14159265f / 180;
        const unsigned x = (unsigned)(cx + cosf(a) * radius), y = (unsigned)(cy + sinf(a) * radius);
        const bool on = pixels[(y * W + x) * 4] > 127;
        if (i && on != last) {
            if (counted && i > 360) {
                if (last) {
                    *shortest = run < *shortest ? run : *shortest;
                    *longest = run > *longest ? run : *longest;
                }
                dashes += on;
            }
            counted = true;
            run = 0;
        }
        run++;
        last = on;
    }
    return dashes;
}

static void turned(Vivid *ui) {
    vivid_node(ui, VV_ROOT, (VividNode){.absolute = true, .x = 30, .y = 30, .width = 40, .height = 40,
        .turn = 45, .fill = white});
}

static void pens(Vivid *ui) {
    static const float dashes[] = {10, 5};
    VividPath *line = vivid_path(), *corner = vivid_path();
    vivid_path_move(line, 0, 0);
    vivid_path_line(line, 40, 0);
    vivid_path_move(corner, 0, 20);
    vivid_path_line(corner, 20, 0);
    vivid_path_line(corner, 40, 20);
    vivid_draw_path(ui, line, (VividPathStyle){.at = {10, 10}, .width = 10, .fill = white});
    vivid_draw_path(ui, line, (VividPathStyle){.at = {10, 30}, .width = 10, .fill = white,
        .cap = VV_CAP_SQUARE});
    vivid_draw_path(ui, line, (VividPathStyle){.at = {10, 50}, .width = 10,
        .fill = white, .cap = VV_CAP_ROUND});
    vivid_draw_path(ui, line, (VividPathStyle){.at = {10, 70}, .width = 10, .fill = white,
        .dashes = dashes, .dash_count = 2});
    vivid_draw_path(ui, line, (VividPathStyle){.at = {10, 90}, .width = 5, .scale = 2, .fill = white,
        .dashes = dashes, .dash_count = 2, .dash_offset = 10});
    vivid_draw_path(ui, corner, (VividPathStyle){.at = {120, 20}, .width = 10, .fill = white});
    vivid_draw_path(ui, corner, (VividPathStyle){.at = {120, 60}, .width = 10, .fill = white, .miter = 1.2f});
    vivid_path_free(line);
    vivid_path_free(corner);
}

static void refused(Vivid *ui) {
    float dashes[VV_DASHES + 1] = {0};
    VividPath *line = square(0, 0, 10, 10);
    vivid_draw_path(ui, line, (VividPathStyle){.width = 2, .fill = white, .dashes = dashes,
        .dash_count = VV_DASHES + 1});
    vivid_draw_path(ui, line, (VividPathStyle){.width = 2, .fill = white,
        .dashes = (float[]){4, -1}, .dash_count = 2});
    vivid_draw_path(ui, line, (VividPathStyle){.width = 2, .fill = white,
        .dashes = (float[]){NAN}, .dash_count = 1});
    vivid_path_free(line);
}

static void nested(Vivid *ui) {
    for (unsigned i = 0; i < 25; ++i) vivid_draw_clip(ui, (VividRect){0, 0, W - 5 * (float)i, H});
    vivid_draw_rect(ui, (VividRect){0, 0, W, 10}, red, 0);
    for (unsigned i = 0; i < 5; ++i) vivid_draw_unclip(ui);
    vivid_draw_rect(ui, (VividRect){0, 10, W, 10}, white, 0);
    for (unsigned i = 0; i < 5; ++i) vivid_draw_unclip(ui);
    vivid_draw_rect(ui, (VividRect){0, 20, W, 10}, blue, 0);
    for (unsigned i = 0; i < 15; ++i) vivid_draw_unclip(ui);
    vivid_draw_rect(ui, (VividRect){0, 30, W, 10}, white, 0);
    vivid_draw_unclip(ui);
    vivid_draw_rect(ui, (VividRect){0, 40, W, 10}, red, 0);
}

static VividImage pair(Vivid *ui) {
    static const uint8_t rgba[] = {255, 0, 0, 255, 255, 0, 0, 255, 0, 0, 255, 255, 0, 0, 255, 255};
    return vivid_image(ui, vivid_key("pair"), 4, 1, rgba, 16);
}

static void zoomed(Vivid *ui) {
    const VividLook look = {.zoom = {-0.5f, 1}};
    vivid_node(ui, VV_ROOT, (VividNode){.width = 80, .height = 40, .image = pair(ui), .look = &look});
}

static void pictures(Vivid *ui) {
    const VividImage image = pair(ui);
    vivid_draw_picture(ui, (VividRect){0, 0, 40, 40}, image, (VividImageStyle){0});
    vivid_draw_picture(ui, (VividRect){50, 0, 40, 40}, image, (VividImageStyle){.turn = 180});
    vivid_draw_picture(ui, (VividRect){100, 0, 40, 40}, image, (VividImageStyle){.tint = true, .ink = white,
        .corners = {.top_left = 20}});
    vivid_draw_picture(ui, (VividRect){150, 0, 40, 40}, image, (VividImageStyle){.fade = 0.5f,
        .zoom = {0.5f, 0.5f}});
}

static void paths(void) {
    VividPath *p = square(1, 2, 4, 6);
    VividRect r;
    vivid_path_translate(p, 9, 8);
    CHECK(vivid_path_bounds(p, &r) && r.x == 10 && r.y == 10 && r.w == 4 && r.h == 6);
    vivid_path_scale(p, 2, -1);
    CHECK(vivid_path_bounds(p, &r) && r.x == 20 && r.y == -16 && r.w == 8 && r.h == 6);
    vivid_path_rotate(p, 90);
    CHECK(vivid_path_bounds(p, &r));
    NEAR(r.x, 10); NEAR(r.y, 20); NEAR(r.w, 6); NEAR(r.h, 8);
    vivid_path_clear(p);
    CHECK(!vivid_path_bounds(p, &r));
    vivid_path_move(p, 1, 1);
    vivid_path_transform(p, (VividMatrix){1, 0, 0, 1, 9, 9});
    vivid_path_arc(p, 5, 5, 0, false, true, 20, 10);
    CHECK(vivid_path_bounds(p, &r) && r.x == 10);
    vivid_path_scale(p, 1e6f, 1);
    CHECK(!vivid_path_bounds(p, &r));
    vivid_path_free(p);
    vivid_path_scale(NULL, 1, 1);
}

int main(void) {
    Vivid *ui = vivid_create(&(VividApp){.view = view, .clear = {0, 0, 0, 1}}, NULL);
    CHECK(ui != NULL);
    if (!ui) return REPORT("brush");
    draw(ui, NULL, gradients);
    CHECK(shows(0, 5, 254, 0, 1) && shows(50, 5, 126, 0, 129) && shows(99, 5, 1, 0, 254));
    CHECK(shows(20, 15, 255, 0, 0) && shows(37, 15, 191, 0, 64) && shows(80, 15, 0, 0, 255));
    CHECK(shows(20, 25, 0, 0, 255) && shows(62, 25, 191, 0, 64) && shows(80, 25, 255, 0, 0));
    CHECK(shows(49, 35, 255, 0, 0) && shows(50, 35, 0, 0, 255));
    CHECK(shows(0, 45, 254, 6, 8) && shows(50, 45, 139, 83, 163) && shows(99, 45, 3, 5, 254));
    CHECK(shows(99, 55, 1, 0, 1) && shows(50, 55, 127, 0, 0));
    draw(ui, node_gradient, NULL);
    CHECK(shows(20, 5, 255, 0, 0) && shows(50, 5, 137, 83, 164) && shows(80, 5, 0, 0, 255));
    draw(ui, NULL, stripes);
    unsigned dense = 0, sparse = 0;
    for (unsigned x = 1; x < W; ++x) {
        dense += pixels[(10 * W + x) * 4] >= 128 && pixels[(10 * W + x - 1) * 4] < 128;
        sparse += pixels[(30 * W + x) * 4] >= 128 && pixels[(30 * W + x - 1) * 4] < 128;
    }
    CHECK(dense >= 12 && dense <= 13 && sparse == 5);
    draw(ui, NULL, box);
    static uint8_t boxed[sizeof(pixels)];
    memcpy(boxed, pixels, sizeof(pixels));
    draw(ui, NULL, filled);
    int most = 0;
    for (size_t i = 0; i < (size_t)W * 70 * 4; ++i)
        most = most > abs(pixels[i] - boxed[i]) ? most : abs(pixels[i] - boxed[i]);
    CHECK(most <= 1);
    CHECK(shows(2, 90, 252, 0, 3) && shows(77, 90, 156, 0, 99));
    draw(ui, shadowed, NULL);
    CHECK(shows(80, 40, 0, 255, 0) && shows(110, 40, 255, 0, 0) && shows(130, 40, 0, 0, 255));
    CHECK(shows(110, 65, 0, 0, 255) && shows(130, 25, 0, 0, 0) && shows(119, 21, 255, 0, 0) &&
        shows(120, 21, 0, 0, 0));
    CHECK(pixels[(40 * W + 33) * 4] > 60 && pixels[(40 * W + 26) * 4] < 60);
    draw(ui, many, NULL);
    CHECK(vivid_stats(ui).instances == 64);
    draw(ui, NULL, borders);
    CHECK(shows(50, 10, 255, 255, 255) && shows(50, 30, 255, 0, 0) && shows(0, 60, 255, 0, 0) &&
        shows(50, 98, 255, 0, 0));
    CHECK(shows(12, 31, 255, 0, 0) && shows(2, 38, 255, 0, 0) && shows(14, 20, 255, 255, 255) &&
        shows(87, 31, 255, 0, 0));
    CHECK(shows(195, 50, 255, 255, 255) && shows(105, 50, 255, 0, 0) && shows(150, 98, 255, 255, 255));
    draw(ui, NULL, dashed);
    int shortest, longest;
    CHECK(walk(50, 50, 48, &shortest, &longest) == 13);
    CHECK(shortest >= 14 && longest <= 19);
    CHECK(shows(111, 4, 255, 255, 255) && shows(189, 4, 255, 255, 255) && shows(111, 58, 255, 255, 255) &&
        shows(189, 58, 255, 255, 255));
    CHECK(shows(110, 70, 255, 255, 255) && shows(190, 70, 255, 255, 255));
    for (unsigned i = 0; i < 40; ++i)
        CHECK(abs(pixels[(4 * W + 110 + i) * 4] - pixels[(4 * W + 190 - i) * 4]) < 4);
    draw(ui, turned, NULL);
    CHECK(shows(50, 50, 255, 255, 255) && shows(63, 64, 164, 164, 164));
    draw(ui, NULL, strange);
    bool finite = true;
    for (unsigned i = 0; i < ui->instance_count; ++i) {
        const VvInstance *in = &ui->instances[i];
        for (unsigned k = 0; k < 4; ++k)
            finite = finite && isfinite(in->uv[k]) && isfinite(in->borders[k]) && isfinite(in->params[k]);
        finite = finite && isfinite(in->offset) && isfinite(in->rect.w) && isfinite(in->rect.h);
    }
    CHECK(ui->instance_count >= 36 && finite);
    draw(ui, NULL, pens);
    CHECK(shows(8, 10, 0, 0, 0) && shows(12, 6, 255, 255, 255) && shows(52, 10, 0, 0, 0));
    CHECK(shows(6, 26, 255, 255, 255) && shows(53, 33, 255, 255, 255) && shows(3, 30, 0, 0, 0));
    CHECK(shows(6, 50, 255, 255, 255) && shows(5, 46, 0, 0, 0));
    CHECK(shows(12, 70, 255, 255, 255) && shows(22, 70, 0, 0, 0) && shows(27, 70, 255, 255, 255) &&
        shows(47, 70, 255, 255, 255));
    CHECK(shows(12, 90, 0, 0, 0) && shows(22, 90, 255, 255, 255) && shows(38, 90, 255, 255, 255) &&
        shows(45, 90, 0, 0, 0));
    CHECK(shows(139, 15, 255, 255, 255) && shows(139, 55, 0, 0, 0) && shows(139, 60, 255, 255, 255));
    CHECK(!vivid_stats(ui).overflow);
    draw(ui, NULL, refused);
    CHECK(vivid_stats(ui).overflow && vivid_stats(ui).instances == 0);
    draw(ui, NULL, nested);
    CHECK(shows(79, 5, 255, 0, 0) && shows(80, 5, 0, 0, 0));
    CHECK(shows(79, 15, 255, 255, 255) && shows(105, 15, 0, 0, 0));
    CHECK(shows(129, 25, 0, 0, 255) && shows(130, 25, 0, 0, 0));
    CHECK(shows(199, 35, 255, 255, 255) && shows(199, 45, 255, 0, 0));
    CHECK(vivid_stats(ui).overflow);
    draw(ui, zoomed, NULL);
    CHECK(shows(10, 20, 0, 0, 0) && shows(25, 20, 0, 0, 255) && shows(55, 20, 255, 0, 0) &&
        shows(65, 20, 0, 0, 0));
    draw(ui, NULL, pictures);
    CHECK(shows(5, 20, 255, 0, 0) && shows(35, 20, 0, 0, 255) && shows(55, 20, 0, 0, 255) &&
        shows(85, 20, 255, 0, 0));
    CHECK(shows(101, 1, 0, 0, 0) && shows(138, 1, 255, 255, 255) && shows(120, 20, 255, 255, 255));
    CHECK(shows(155, 20, 0, 0, 0) && shows(163, 20, 128, 0, 0) && shows(177, 20, 0, 0, 128));
    vivid_destroy(ui);
    paths();
    return REPORT("brush");
}
