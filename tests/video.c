#include "check.h"
#include "../src/internal.h"
#include "../src/video/video.h"
#include "../src/task/thread.h"

static VividFeed *feed;
static VividImage shown;

static void view(Vivid *ui, const void *state) {
    (void)state;
    shown = vivid_feed_image(ui, feed);
    VV_NODE(ui, VV_ROOT, .key = "video", .image = shown, .width = 40, .height = 40);
}

static bool close_to(const uint8_t *p, int r, int g, int b) {
    return abs(p[0] - r) <= 2 && abs(p[1] - g) <= 2 && abs(p[2] - b) <= 2 && p[3] == 255;
}

static void colors(void) {
    uint8_t out[4 * 6];
    const uint8_t rgba[] = {200, 100, 50, 128, 10, 20, 30, 255};
    VividFrameData f = {VV_PIXELS_RGBA, 2, 1, {rgba}, {0}, 0, 0, 0};
    CHECK(vv_frame_valid(&f) && f.strides[0] == 8);
    vv_frame_convert(&f, out);
    CHECK(out[0] == 100 && out[1] == 50 && out[2] == 25 && out[3] == 128 && close_to(out + 4, 10, 20, 30));
    f.format = VV_PIXELS_BGRA;
    f.opaque = true;
    vv_frame_convert(&f, out);
    CHECK(close_to(out, 50, 100, 200) && close_to(out + 4, 30, 20, 10));

    const uint8_t y[] = {235, 235, 81, 16, 16, 81}, u[] = {128, 90}, v[] = {128, 240},
        uv[] = {128, 128, 90, 240};
    VividFrameData i = {VV_PIXELS_I420, 3, 2, {y, u, v}, {0}, 0, 0, 0};
    CHECK(vv_frame_valid(&i) && i.strides[1] == 2);
    vv_frame_convert(&i, out);
    CHECK(close_to(out, 255, 255, 255) && close_to(out + 8, 254, 0, 0) && close_to(out + 12, 0, 0, 0));
    VividFrameData n = {VV_PIXELS_NV12, 3, 2, {y, uv}, {0}, 0, 0, 0};
    uint8_t same[sizeof(out)];
    CHECK(vv_frame_valid(&n) && n.strides[1] == 4);
    vv_frame_convert(&n, same);
    CHECK(!memcmp(out, same, sizeof(out)));
    const uint8_t hd[] = {63, 63}, hu[] = {102}, hv[] = {240};
    VividFrameData h = {VV_PIXELS_I420, 2, 1, {hd, hu, hv}, {0}, .bt709 = true};
    CHECK(vv_frame_valid(&h));
    vv_frame_convert(&h, out);
    CHECK(close_to(out, 255, 0, 0));
    h.full = true;
    const uint8_t gray[] = {77, 200}, middle[] = {128};
    h.planes[0] = gray;
    h.planes[1] = h.planes[2] = middle;
    vv_frame_convert(&h, out);
    CHECK(close_to(out, 77, 77, 77) && close_to(out + 4, 200, 200, 200));
}

static void refused(void) {
    const uint8_t p[16] = {0};
    const VividFrameData bad[] = {
        {VV_PIXELS_RGBA, 0, 2, {p}, {0}, 0, 0, 0}, {VV_PIXELS_RGBA, 2, 2, {NULL}, {0}, 0, 0, 0},
        {VV_PIXELS_RGBA, 2, 2, {p}, {7}, 0, 0, 0}, {VV_PIXELS_RGBA, 100000, 2, {p}, {0}, 0, 0, 0},
        {VV_PIXELS_I420, 2, 2, {p, p}, {0}, 0, 0, 0}, {VV_PIXELS_I420, 4, 2, {p, p, p}, {4, 1, 2}, 0, 0, 0},
        {(VividPixels)9, 2, 2, {p, p, p}, {0}, 0, 0, 0}, {VV_PIXELS_RGBA, 1, 4, {p}, {SIZE_MAX / 2}, 0, 0, 0},
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(*bad); ++i) CHECK(!vivid_feed_send(feed, &bad[i]));
    CHECK(!vivid_feed_send(NULL, &bad[0]) && !vivid_feed_send(feed, NULL));
    CHECK(vivid_feed_stats(feed).sent == 0);
}

static uint8_t pixels[200 * 200 * 4];
static bool push(unsigned w, unsigned h) {
    return vivid_feed_send(feed, &(VividFrameData){.width = w, .height = h,
        .planes = {pixels}, .opaque = true});
}

static VV_THREAD camera(void *data) {
    VividFeed *own = data;
    for (unsigned i = 0; i < 400; ++i)
        vivid_feed_send(own, &(VividFrameData){.width = 160 + i % 2, .height = 90,
            .planes = {pixels}, .opaque = true});
    vivid_feed_free(own);
    return VV_THREAD_END;
}

int main(void) {
    colors();
    feed = vivid_feed();
    refused();
    Vivid *ui = vivid_create(&(VividApp){.view = view}, NULL);
    CHECK(vivid_frame(ui, 100, 100, 1, 0) && !shown.index && !vivid_poll(ui, 0));
    CHECK(push(200, 200) && vivid_poll(ui, 0));
    CHECK(vivid_frame(ui, 100, 100, 1, 0) && shown.index && vivid_image_size(ui, shown).w == 200);
    CHECK(!vivid_poll(ui, 0));
    const VividImage first = shown;
    CHECK(push(200, 200) && push(200, 200) && push(200, 200) && vivid_poll(ui, 0));
    CHECK(vivid_frame(ui, 100, 100, 1, 0) && shown.index == first.index &&
        shown.generation == first.generation);
    VividFeedStats s = vivid_feed_stats(feed);
    CHECK(s.sent == 4 && s.shown == 2 && s.dropped == 2 && s.width == 200);
    CHECK(vivid_stats(ui).images == 1);
    CHECK(push(64, 64) && vivid_poll(ui, 0) && vivid_frame(ui, 100, 100, 1, 0));
    CHECK(vivid_image_size(ui, shown).w == 64);
    vivid_feed_clear(feed);
    CHECK(vivid_poll(ui, 0) && vivid_frame(ui, 100, 100, 1, 0) && !shown.index);

    VvThread threads[3];
    unsigned running = 0;
    for (; running < 3; ++running) if (!vv_thread(&threads[running], camera, vivid_feed_share(feed))) break;
    CHECK(running == 3);
    for (unsigned i = 0; i < 200; ++i) { vivid_poll(ui, 0); vivid_frame(ui, 100, 100, 1, 0); }
    for (unsigned i = 0; i < running; ++i) vv_join(threads[i]);
    vivid_poll(ui, 0);
    vivid_frame(ui, 100, 100, 1, 0);
    s = vivid_feed_stats(feed);
    CHECK(s.sent == s.shown + s.dropped);

    vivid_destroy(ui);
    CHECK(push(10, 10) && push(12, 12));
    ui = vivid_create(&(VividApp){.view = view}, NULL);
    CHECK(vivid_frame(ui, 100, 100, 1, 0) && vivid_image_size(ui, shown).w == 12);
    vivid_feed_free(feed);
    feed = NULL;
    CHECK(vivid_frame(ui, 100, 100, 1, 0) && !shown.index);
    vivid_destroy(ui);
    vivid_feed_free(NULL);
    return REPORT("Video");
}
