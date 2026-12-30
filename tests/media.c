#include "temp.h"
#include "check.h"
#include "../src/internal.h"

static const char icon[] =
    "<?xml version='1.0'?><svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' "
    "stroke='currentColor' stroke-width='2'><g transform='translate(1 1) rotate(0)'><path d='M4 6h16M4 12h16'/>"
    "<circle cx='12' cy='12' r='4' fill='#f00'/><rect x='2' y='2' width='4' height='4' rx='1'/></g></svg>";
static const uint8_t png[] = {
    0x89,0x50,0x4e,0x47,0x0d,0x0a,0x1a,0x0a,0,0,0,0x0d,0x49,0x48,0x44,0x52,0,0,0,1,0,0,0,1,8,2,0,0,0,0x90,0x77,0x53,0xde,
        0,0,0,0x0c,0x49,0x44,0x41,0x54,8,0xd7,0x63,0xf8,0xcf,0xc0,0,0,3,1,1,0,0x18,0xdd,0x8d,0xb0,0,0,0,0,0x49,0x45,0x4e,0x44,0xae,0x42,0x60,0x82};
static VividImage image;
static bool painted;

static void paint(Vivid *ui, VividRect b, void *context) {
    VividPath *path = context;
    painted = true;
    vivid_draw_rect(ui, b, VV_COLOR(0x202020), 4);
    vivid_draw_line(ui, (VividPoint){b.x, b.y}, (VividPoint){b.x + b.w, b.y + b.h}, 2, VV_COLOR(0xff0000));
    vivid_draw_dashes(ui, (VividPoint){b.x, b.y}, (VividPoint){b.x + 1e9f, b.y}, 1,
        0.001f, VV_COLOR(0xff0000));
    vivid_draw_polyline(ui, (VividPoint[]){{0, 0}, {NAN, 1}, {5, 5}}, 3, 1, VV_COLOR(0xff));
    vivid_draw_circle(ui, (VividPoint){b.x + 20, b.y + 20}, 10, VV_COLOR(0x00ff00));
    vivid_draw_arc(ui, (VividPoint){b.x + 40, b.y + 40}, 10, 3, 0, 270, VV_COLOR(0x00ff));
    vivid_draw_text(ui, (VividPoint){b.x, b.y}, &(VividText){.text = "Label", .size = 12},
        0, VV_COLOR(0xffffff));
    vivid_draw_clip(ui, (VividRect){b.x, b.y, 5, 5});
    vivid_draw_fill(ui, path, (VividPoint){b.x, b.y}, 1, false, VV_COLOR(0xffffff));
    vivid_draw_stroke(ui, path, (VividPoint){b.x, b.y}, 1, 2, VV_COLOR(0xffffff));
    vivid_draw_image(ui, b, image, (VividRect){0}, 0, 1);
}

static void view(Vivid *ui, const void *path) {
    VV_NODE(ui, VV_ROOT, .key = "canvas", .role = VV_CANVAS, .paint = paint, .paint_context = (void *)path,
        .width = 80, .height = 80);
    VV_NODE(ui, VV_ROOT, .role = VV_IMAGE, .image = image, .width = 40, .height = 40, .tint = true,
        .ink = VV_COLOR(0xff00ff));
}

static void colors(void) {
    VividColor c;
    CHECK(vivid_css("#f00", &c) && c.r == 1 && c.g == 0 && c.a == 1);
    CHECK(vivid_css("#00ff0080", &c) && c.g == 1 && fabsf(c.a - 0.502f) < 0.01f);
    CHECK(vivid_css("rgb(255, 128, 0)", &c) && c.r == 1);
    CHECK(vivid_css("rgba(0,0,0,.5)", &c) && c.a == 0.5f);
    CHECK(vivid_css("hsl(120, 100%, 50%)", &c) && c.g > 0.99f && c.r < 0.01f);
    CHECK(vivid_css("rebeccapurple", &c) && vivid_css("Transparent", &c) && c.a == 0);
    CHECK(!vivid_css("#ff", &c) && !vivid_css("", &c) && !vivid_css("rgb(", &c) && !vivid_css("nocolor", &c));
    CHECK(vivid_contrast(VV_COLOR(0xffffff), VV_COLOR(0)) > 20.9f);
}

static void paths(void) {
    VividPath *p = vivid_path();
    CHECK(vivid_path_svg(p, "M4 6h16v4H4zm1-1.5.5-.5a1 1 0 011 1Q3 3 4 4T5 5C1 2 3 4 5 6S7 8 9 10"));
    CHECK(!vivid_path_svg(p, "M4") && !vivid_path_svg(p, "L nope") &&
        !vivid_path_svg(p, "M0 0 A1 1 0 2 1 3 3"));
    vivid_path_free(p);
}

static uint32_t checksum(const uint8_t *p, size_t n) {
    uint32_t c = 0xffffffff;
    while (n--) { c ^= *p++; for (unsigned k = 0; k < 8; ++k) c = c & 1 ? 0xedb88320 ^ c >> 1 : c >> 1; }
    return ~c;
}

static size_t exif(uint8_t *to, unsigned turn, bool little) {
    static const uint8_t ii[] = {'I', 'I', '*', 0, 8, 0, 0, 0, 1, 0, 0x12, 1, 3, 0, 1, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0};
    static const uint8_t mm[] = {'M', 'M', 0, '*', 0, 0, 0, 8, 0, 1, 1, 0x12, 0, 3, 0, 0, 0, 1,
        0, 0, 0, 0, 0, 0, 0, 0};
    memcpy(to, little ? ii : mm, sizeof(ii));
    to[little ? 18 : 19] = (uint8_t)turn;
    return sizeof(ii);
}

static VividImage corner;
static void quarters(Vivid *ui, const void *state) {
    (void)state;
    if (corner.index) {
        VV_NODE(ui, VV_ROOT, .role = VV_IMAGE, .image = corner, .fit = VV_FIT_FILL, .grow = 1);
        return;
    }
    const VividId row = VV_NODE(ui, VV_ROOT, .flow = VV_ROW, .grow = 1);
    VV_NODE(ui, row, .width = 48, .height = 20, .fill = VV_COLOR(0xff0000));
}

static void orientations(void) {
    uint8_t head[64] = {0xff, 0xd8, 0xff, 0xe0, 0, 4, 0, 0, 0xff, 0xe1, 0, 34};
    memcpy(head + 12, "Exif\0\0", 6);
    for (unsigned little = 0; little < 2; ++little) {
        exif(head + 18, 6, little);
        CHECK(vv_orientation(head, sizeof(head)) == 6);
        for (size_t n = 0; n < 40; ++n) (void)vv_orientation(head, n);
    }
    exif(head + 18, 9, true);
    CHECK(!vv_orientation(head, sizeof(head)) && !vv_orientation("II*\0\xff\xff\xff\xff________", 16) &&
        !vv_orientation("RIFF\xff\xff\xff\xffWEBPEXIF", 16));
    static const VividPoint corners[9] = {{0, 0}, {0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, 0},
        {1, 0}, {1, 1}, {0, 1}};
    char folder[256], path[300];
    CHECK(temp_folder(folder, sizeof(folder)));
    snprintf(path, sizeof(path), "%s/turn.png", folder);
    corner = (VividImage){0};
    Vivid *ui = vivid_create(&(VividApp){.view = quarters}, NULL);
    CHECK(vivid_frame(ui, 96, 40, 1, 0) && vivid_png(ui, path));
    static uint8_t file[65536], with[65536 + 64];
    FILE *f = fopen(path, "rb");
    const size_t bytes = f ? fread(file, 1, sizeof(file), f) : 0;
    if (f) fclose(f);
    remove(path);
    rmdir(folder);
    for (unsigned turn = 1; turn <= 8 && bytes > 33; ++turn) {
        uint8_t *to = with;
        memcpy(to, file, 33);
        const size_t size = exif(to + 41, turn, turn & 1);
        memcpy(to + 33, (const uint8_t[]){0, 0, 0, (uint8_t)size, 'e', 'X', 'I', 'f'}, 8);
        const uint32_t sum = checksum(to + 37, size + 4);
        for (unsigned i = 0; i < 4; ++i) to[41 + size + i] = (uint8_t)(sum >> (24 - 8 * i));
        memcpy(to + 45 + size, file + 33, bytes - 33);
        corner = vivid_picture_data(ui, turn, with, bytes + 12 + size);
        const VividSize shown = vivid_image_size(ui, corner);
        CHECK(shown.w == (turn > 4 ? 40 : 96) && shown.h == (turn > 4 ? 96 : 40));
        VvDecoded d = {0};
        CHECK(vv_decode_upright(with, bytes + 12 + size, 1, &d));
        for (unsigned k = 0; d.rgba && k < 4; ++k) {
            const unsigned x = k & 1, y = k >> 1;
            const uint8_t *p = d.rgba + (((size_t)y * (d.height - 1)) * d.width + (size_t)x * (d.width - 1)) *
                4;
            const bool red = p[0] > 200 && p[1] < 60;
            CHECK(red == ((float)x == corners[turn].x && (float)y == corners[turn].y));
        }
        free(d.rgba);
        free(d.delays);
    }
    vivid_destroy(ui);
}

int main(void) {
    orientations();
    colors();
    paths();
    VividPath *path = vivid_path();
    vivid_path_svg(path, "M0 0L30 0L30 30Z");
    Vivid *ui = vivid_create(&(VividApp){.view = view}, path);
    image = vivid_svg(ui, vivid_key("icon"), icon, sizeof(icon) - 1, 48, 48);
    CHECK(vivid_image_size(ui, image).w == 48);
    CHECK(!vivid_svg(ui, vivid_key("bad"), "<svg", 4, 48, 48).generation);
    CHECK(!vivid_svg(ui, vivid_key("big"), icon, sizeof(icon) - 1, 1u << 30, 1u << 30).generation);
    const VividImage red = vivid_picture_data(ui, vivid_key("png"), png, sizeof(png));
#if defined(__APPLE__)
    CHECK(vivid_image_size(ui, red).w == 1);
#else
    (void)red;
#endif
    CHECK(!vivid_picture_data(ui, vivid_key("cut"), png, 40).generation);
    CHECK(!vivid_picture_file(ui, "/nonexistent.png").generation);
    CHECK(vivid_frame(ui, 200, 200, 2, 1) && painted && !vivid_stats(ui).overflow);
    vivid_image_drop(ui, vivid_key("icon"));
    CHECK(vivid_image_size(ui, image).w == 0);
    vivid_frame(ui, 200, 200, 2, 2);
    for (unsigned i = 0; i < 400; ++i)
        vivid_svg(ui, vivid_key("again"), icon, sizeof(icon) - 1, 200 + i % 7, 200);
    CHECK(vivid_stats(ui).images <= 8);
    for (unsigned i = 0; i < 60; ++i) {
        vivid_svg(ui, vivid_key("resized"), icon, sizeof(icon) - 1, 150 + i, 150);
        vivid_frame(ui, 200, 200, 2, 3 + i);
    }
    CHECK(vivid_stats(ui).images <= 16);
    vivid_destroy(ui);
    vivid_path_free(path);
    return REPORT("media");
}
