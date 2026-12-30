#include "check.h"
#include "../src/internal.h"
#include "../src/capture/capture.h"

static VividCapture *held;
static unsigned stops, messages;
static bool refuse;
static const uint8_t pixels[4 * 4 * 4];

static bool start(void *host, VividCapture *c) {
    (void)host;
    if (refuse) return false;
    held = vv_capture_keep(c);
    return (c->native = calloc(1, 8)) != NULL;
}

static void stop(VividCapture *c) { (void)c; stops++; }
static const VvCaptureHost films = {start, stop};
static VvHost host;

static void view(Vivid *ui, const void *state) { (void)ui; (void)state; }

static bool update(void *state, VividEvent e) {
    (void)state;
    messages += e.kind == VV_MESSAGE && e.action == 7;
    return false;
}

static VV_THREAD answer(void *data) {
    VividCapture *c = data;
    vv_capture_stage(c, VV_CAPTURE_RUNNING, NULL);
    for (unsigned i = 0; i < 100; ++i)
        vivid_feed_send(c->feed, &(VividFrameData){.width = 4, .height = 4, .planes = {pixels}});
    vv_capture_stage(c, VV_CAPTURE_STOPPED, "Unplugged");
    vv_capture_stage(c, VV_CAPTURE_FAILED, "Too late");
    vv_capture_drop(c);
    return VV_THREAD_END;
}

int main(void) {
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, NULL);
    VividFeed *feed = vivid_feed();
    CHECK(!vivid_capture_available(ui) && !vivid_capture(ui, feed, (VividCaptureOptions){0}));
    host = *ui->hub->host;
    host.capture = &films;
    ui->hub->host = &host;
    CHECK(vivid_capture_available(ui) && !vivid_capture(ui, NULL, (VividCaptureOptions){0}));
    refuse = true;
    CHECK(!vivid_capture(ui, feed, (VividCaptureOptions){0}));
    refuse = false;

    VividCapture *c = vivid_capture(ui, feed, (VividCaptureOptions){.action = 7, .rate = 9999});
    CHECK(c && c->options.rate == 240 && vivid_capture_stage(c) == VV_CAPTURE_STARTING &&
        !*vivid_capture_error(c));
    VvThread thread;
    if (vv_thread(&thread, answer, held)) vv_join(thread);
    vivid_poll(ui, 0);
    CHECK(messages == 2 && vivid_capture_stage(c) == VV_CAPTURE_STOPPED &&
        !strcmp(vivid_capture_error(c), "Unplugged"));
    CHECK(vivid_feed_stats(feed).sent == 100);
    vivid_capture_stop(c);
    CHECK(stops == 1);

    c = vivid_capture(ui, feed, (VividCaptureOptions){.action = 7});
    CHECK(c != NULL);
    vivid_capture_stop(c);
    vivid_feed_free(feed);
    vivid_destroy(ui);
    if (vv_thread(&thread, answer, held)) vv_join(thread);
    CHECK(messages == 2 && stops == 2);
    vivid_capture_stop(NULL);
    CHECK(vivid_capture_stage(NULL) == VV_CAPTURE_STOPPED);
    return REPORT("Capture");
}
