#include "../page.h"
#include <math.h>

enum { WIDE = 160, HIGH = 90, TILES = 16 * 8, PLAY = 1, FIT, STRETCH, PIXELS, WEB, ASK };

static VividFeed *feed;
static VividWeb *web;
static char said[120] = "Nothing from the page yet.";
static const char page[] =
    "<!doctype html><title>Stock</title><style>:root{color-scheme:light dark}body{font:15px system-ui;padding:20px}"
    "button{font:inherit;padding:6px 14px}</style><h3>A page of its own</h3><p>The system's web engine draws this.</p>"
    "<button onclick=\"vivid.postMessage('The page counted ' + ++n + ' clicks.')\">Count</button>"
    "<script>let n = 0; window.tint = () => document.body.style.background = 'hsl(' + 40 * ++n + ' 60% 50% / .3)'</script>";
static bool playing, pixelated = true, stretch;
static unsigned fit;
static int chosen = 37;
static const char *const fits[] = {"Contain", "Cover", "Stretch"};

static void make_frame(double time) {
    static uint8_t y[WIDE * HIGH], u[WIDE * HIGH / 4], v[WIDE * HIGH / 4];
    for (int row = 0; row < HIGH; ++row)
        for (int col = 0; col < WIDE; ++col)
            y[row * WIDE + col] = (uint8_t)(126 + 60 * sin(col * 0.07 + time * 2) + 40 *
                sin(row * 0.11 - time));
    for (int row = 0; row < HIGH / 2; ++row)
        for (int col = 0; col < WIDE / 2; ++col) {
            u[row * WIDE / 2 + col] = (uint8_t)(128 + 70 * sin(col * 0.05 + time));
            v[row * WIDE / 2 + col] = (uint8_t)(128 + 70 * cos(row * 0.08 + time * 1.3));
        }
    vivid_feed_send(feed, &(VividFrameData){.format = VV_PIXELS_I420, .width = WIDE,
        .height = HIGH, .planes = {y, u, v}});
}

static VividColor shade(int i) {
    const float wave = 0.5f + 0.5f * sinf((float)(i % 16) * 0.55f + (float)(i / 16) * 0.9f);
    return (VividColor){0.10f + 0.12f * wave, 0.42f + 0.30f * wave, 0.50f + 0.18f * wave, 1};
}

static const VividSize world = {320, 160};

static void view(Vivid *ui, VividId parent) {
    if (!feed) { feed = vivid_feed(); make_frame(0); }
    if (playing) vivid_animate(ui);
    const VividFeedStats s = vivid_feed_stats(feed);
    Section("Video") {
        Examples() {
            PushButton(playing ? "Pause" : "Play", .key = "play", .action = PLAY, .variant = VV_LIGHT,
                .icon = playing ? "pause" : "play");
            for (unsigned i = 0; i < 3; ++i)
                PushButton(fits[i], .action = FIT, .index = i, .size = VV_XS,
                           .variant = fit == i ? VV_FILLED : VV_NEUTRAL);
        }
        Row(.gap = 12, .align = VV_START, .wrap = true) {
            VideoView(feed, .key = "video", .width = 320, .height = 200,
                .fit = fit == 1 ? VV_FIT_COVER : VV_FIT_CONTAIN, .stretch = fit == 2, .label = "Waves");
            VideoView(NULL, .key = "off", .width = 200, .height = 200, .placeholder = "Camera is off");
        }
        Label(vivid_format(ui, "Frames shown: %llu, dropped: %llu", (unsigned long long)s.shown,
            (unsigned long long)s.dropped), .size = VV_SM, .dimmed = true);
    }
    Section("GPU view") {
        static VividSprite tiles[TILES + 1];
        for (int i = 0; i < TILES; ++i)
            tiles[i] = (VividSprite){.rect = {(float)(i % 16) * 20, (float)(i / 16) * 20, 20, 20},
                .fill = shade(i), .outline = VV_COLOR(0xffffff), .border = i == chosen ? 2 : 0};
        tiles[TILES] = (VividSprite){.rect = {140 + 100 * (float)sin(vivid_time(ui)) * playing, 64, 32, 32},
            .image = vivid_feed_image(ui, feed), .source = {0.25f, 0.1f, 0.5f, 0.8f}, .radius = 16};
        Examples() {
            PushButton(stretch ? "Keep the shape" : "Stretch", .key = "stretch", .action = STRETCH,
                .size = VV_XS, .variant = VV_NEUTRAL);
            PushButton(pixelated ? "Smooth edges" : "Whole pixels", .key = "pixels", .action = PIXELS,
                .size = VV_XS, .variant = VV_NEUTRAL);
        }
        GpuView(.key = "board", .label = "Board", .sprites = tiles, .count = TILES + 1, .size = world,
            .stretch = stretch, .pixelated = pixelated, .height = 260);
        Label("129 sprites in one node. The picture is the video from above.", .size = VV_SM, .dimmed = true);
    }
    if (!web) web = vivid_web((VividWebOptions){.html = page, .action = WEB, .forgetful = true});
    Section("Web page") {
        Examples() PushButton("Change its color", .key = "ask", .action = ASK, .size = VV_XS,
            .variant = VV_NEUTRAL, .disabled = !vivid_web_available(ui));
        WebView(web, .key = "web", .height = 180, .label = "Stock");
        Label(said, .key = "said", .size = VV_SM, .dimmed = true);
    }
}

static bool update(VividEvent e) {
    switch (e.action) {
        case PLAY: playing = !playing; return true;
        case FIT: fit = e.index; return true;
        case STRETCH: stretch = !stretch; return true;
        case ASK: vivid_web_run(web, "tint()"); return false;
        case WEB:
            if (e.index == VV_WEB_MESSAGE && e.text) snprintf(said, sizeof(said), "%s", e.text);
            return true;
        case PIXELS: pixelated = !pixelated; return true;
        default: return false;
    }
}

const Page page_media = {"Media", "film", view, update};
