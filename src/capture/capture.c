#include "capture.h"
#include <vivid/task.h>

VividCapture *vv_capture_keep(VividCapture *c) {
    atomic_fetch_add_explicit(&c->references, 1, memory_order_relaxed);
    return c;
}

void vv_capture_drop(VividCapture *c) {
    if (atomic_fetch_sub_explicit(&c->references, 1, memory_order_acq_rel) != 1) return;
    vivid_feed_free(c->feed);
    vivid_sender_free(c->sender);
    vv_lock_close(&c->lock);
    free(c->native);
    free(c);
}

void vv_capture_send(VividCapture *c, const VividFrameData *frame) {
    vv_lock(&c->lock);
    if (!c->stopped) vivid_feed_send(c->feed, frame);
    vv_unlock(&c->lock);
}

void vv_capture_stage(VividCapture *c, VividCaptureStage stage, const char *error) {
    vv_lock(&c->lock);
    const bool news = !c->stopped && c->stage < VV_CAPTURE_REFUSED && c->stage != stage;
    if (news) {
        c->stage = stage;
        snprintf(c->error, sizeof(c->error), "%s", error ? error : "");
    }
    vv_unlock(&c->lock);
    if (news) vivid_send(c->sender, c->options.action, NULL, NULL);
}

bool vivid_capture_available(const Vivid *ui) { return ui && ui->hub->host->capture; }

VividCapture *vivid_capture(Vivid *ui, VividFeed *feed, VividCaptureOptions options) {
    if (!vivid_capture_available(ui) || !feed) return NULL;
    VividCapture *c = calloc(1, sizeof(*c));
    if (!c) return NULL;
    vv_lock_open(&c->lock);
    atomic_init(&c->references, 1);
    if (!options.rate) options.rate = 30;
    if (options.rate > 240) options.rate = 240;
    c->options = options;
    c->feed = vivid_feed_share(feed);
    c->sender = vivid_sender(ui);
    c->host = ui->hub->host->capture;
    if (c->sender && c->host->start(ui->hub->host_data, c)) return c;
    vv_capture_drop(c);
    return NULL;
}

VividCaptureStage vivid_capture_stage(VividCapture *c) {
    if (!c) return VV_CAPTURE_STOPPED;
    vv_lock(&c->lock);
    const VividCaptureStage stage = c->stage;
    vv_unlock(&c->lock);
    return stage;
}

const char *vivid_capture_error(VividCapture *c) {
    return vivid_capture_stage(c) >= VV_CAPTURE_REFUSED && c ? c->error : "";
}

void vivid_capture_stop(VividCapture *c) {
    if (!c) return;
    vv_lock(&c->lock);
    c->stopped = true;
    vv_unlock(&c->lock);
    c->host->stop(c);
    vv_capture_drop(c);
}
