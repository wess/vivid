#include "../check.h"
#include <vivid/kit.h>

static VividFeed *feed;
static VividGpuView scene;
static unsigned drawn, sized;
static VividSize size;

static bool measured(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui; (void)context;
    sized++;
    size = (VividSize){e->x, e->y};
    return false;
}

static void over(Vivid *ui, VividRect bounds, void *context) {
    (void)ui;
    (void)context;
    drawn += bounds.w > 0;
}

static void view(Vivid *ui, const void *data) {
    (void)data;
    Column(.width = 320, .align = VV_STRETCH) {
        VideoView(feed, .key = "video", .on = measured);
        VideoView(feed, .key = "fixed", .height = 50, .fit = VV_FIT_COVER);
        VideoView(NULL, .key = "none", .placeholder = "Camera is off");
        vivid_gpuview(ui, parent, scene);
    }
}

static void at(Vivid *ui, double time) { vivid_poll(ui, time); CHECK(vivid_frame(ui, 320, 800, 1, time)); }

static bool says(const Vivid *ui, const char *words) {
    char text[8192] = "";
    FILE *file = tmpfile();
    if (!file || !vivid_tree(ui, file)) return false;
    rewind(file);
    text[fread(text, 1, sizeof(text) - 1, file)] = 0;
    fclose(file);
    return strstr(text, words) != NULL;
}

static void fitting(void) {
    const VividSize wide = {200, 100};
    const VividRect box = {10, 20, 100, 100};
    static const struct { VividFit fit; VividRect want; } all[] = {
        {VV_FIT_FILL, {10, 20, 100, 100}}, {VV_FIT_CONTAIN, {10, 45, 100, 50}},
        {VV_FIT_COVER, {-40, 20, 200, 100}},
        {VV_FIT_DOWN, {10, 45, 100, 50}}, {VV_FIT_NONE, {-40, 20, 200, 100}},
    };
    for (size_t i = 0; i < sizeof(all) / sizeof(*all); ++i) {
        const VividRect r = vivid_fit(wide, box, all[i].fit), w = all[i].want;
        CHECK(fabsf(r.x - w.x) + fabsf(r.y - w.y) + fabsf(r.w - w.w) + fabsf(r.h - w.h) < 0.01f);
    }
    CHECK(vivid_fit((VividSize){20, 10}, box, VV_FIT_DOWN).w == 20);
    CHECK(vivid_fit((VividSize){0, 10}, box, VV_FIT_COVER).w == 0 && vivid_fit(wide,
        (VividRect){0, 0, -5, 5}, VV_FIT_FILL).w == 0);
    CHECK(vivid_fit((VividSize){NAN, 10}, box, VV_FIT_CONTAIN).w == 0 &&
        vivid_fit(wide, (VividRect){0, 0, INFINITY, 5}, VV_FIT_COVER).h == 0);
    CHECK(vivid_fit((VividSize){1e-30f, 1e30f}, box, VV_FIT_COVER).h == 0);
}

int main(void) {
    fitting();
    static uint8_t pixels[320 * 180 * 4];
    feed = vivid_feed();
    scene = (VividGpuView){.key = "scene", .size = {100, 50}, .paint = over};
    Vivid *ui = vivid_create(&(VividApp){.view = view}, NULL);
    at(ui, 0);
    NEAR(rect_of(ui, "video").h, 120);
    CHECK(!sized);
    CHECK(says(ui, "No signal") && says(ui, "Camera is off"));
    CHECK(vivid_feed_send(feed, &(VividFrameData){.width = 320, .height = 180,
        .planes = {pixels}, .opaque = true}));
    at(ui, 1);
    NEAR(rect_of(ui, "video").h, 180);
    NEAR(rect_of(ui, "fixed").h, 50);
    NEAR(rect_of(ui, "scene").h, 240);
    CHECK(drawn == 2);
    CHECK(sized == 1 && size.w == 320 && size.h == 180);
    CHECK(vivid_feed_send(feed, &(VividFrameData){.width = 320, .height = 180,
        .planes = {pixels}, .opaque = true}));
    at(ui, 1.1);
    CHECK(sized == 1);
    CHECK(vivid_feed_send(feed, &(VividFrameData){.width = 160, .height = 90,
        .planes = {pixels}, .opaque = true}));
    at(ui, 1.2);
    CHECK(sized == 2 && size.w == 160 && size.h == 90);

    const unsigned empty = vivid_stats(ui).instances;
    VividSprite sprites[] = {
        {.rect = {0, 0, 10, 10}, .fill = VV_COLOR(0xff0000)},
        {.rect = {-500, 0, 10, 10}, .fill = VV_COLOR(0xff0000)},
        {.rect = {0, 0, NAN, 10}, .fill = VV_COLOR(0xff0000)},
        {.rect = {0, 0, 10, 10}, .fill = VV_COLOR(0xff0000), .fade = 1},
        {.rect = {90, 40, 10, 10}, .fill = VV_COLOR(0x00ff00), .border = 1, .radius = 2},
    };
    scene.sprites = sprites;
    scene.count = 5;
    at(ui, 2);
    CHECK(vivid_stats(ui).instances == empty + 2);
    CHECK(vivid_stats(ui).nodes < 12);

    const VividRect r = {0, 0, 320, 240};
    VividPoint p = vivid_gpuview_point(r, (VividSize){100, 50}, VV_FIT_CONTAIN, false,
        (VividPoint){160, 120});
    NEAR(p.x, 50);
    NEAR(p.y, 25);
    p = vivid_gpuview_point(r, (VividSize){100, 50}, VV_FIT_CONTAIN, false, (VividPoint){0, 40});
    CHECK(fabsf(p.x) < 0.01f && fabsf(p.y) < 0.01f);
    p = vivid_gpuview_point(r, (VividSize){100, 50}, VV_FIT_COVER, false, (VividPoint){160, 0});
    CHECK(fabsf(p.x - 50) < 0.01f && fabsf(p.y) < 0.01f);
    p = vivid_gpuview_point(r, (VividSize){100, 50}, VV_FIT_CONTAIN, true, (VividPoint){320, 240});
    CHECK(fabsf(p.x - 100) < 0.01f && fabsf(p.y - 50) < 0.01f);
    p = vivid_gpuview_point((VividRect){0}, (VividSize){0}, VV_FIT_CONTAIN, false, (VividPoint){3, 3});
    CHECK(isfinite(p.x) && isfinite(p.y));
    vivid_destroy(ui);
    vivid_feed_free(feed);
    return REPORT("Media kit");
}
