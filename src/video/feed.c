#include "video.h"
#include "../task/thread.h"
#include <vivid/task.h>

struct VividFeed {
    VvLock lock;
    atomic_uint references;
    uint8_t *pixels;
    unsigned width, height;
    VividFeedStats stats;
    VividKey key;
    VividSender *viewer;
    bool cleared;
};

VividFeed *vivid_feed(void) {
    static atomic_ullong serial;
    VividFeed *f = calloc(1, sizeof(*f));
    if (!f) return NULL;
    vv_lock_open(&f->lock);
    atomic_init(&f->references, 1);
    f->key = vivid_indexkey(vivid_key("vivid.feed"), atomic_fetch_add(&serial, 1));
    return f;
}

VividFeed *vivid_feed_share(VividFeed *f) {
    if (f) atomic_fetch_add_explicit(&f->references, 1, memory_order_relaxed);
    return f;
}

void vivid_feed_free(VividFeed *f) {
    if (!f || atomic_fetch_sub_explicit(&f->references, 1, memory_order_acq_rel) != 1) return;
    vivid_sender_free(f->viewer);
    vv_lock_close(&f->lock);
    free(f->pixels);
    free(f);
}

/* Called with the lock held. */
static void put(VividFeed *f, uint8_t *pixels, unsigned w, unsigned h) {
    const bool waiting = f->pixels || f->cleared;
    free(f->pixels);
    f->pixels = pixels;
    f->cleared = !pixels;
    f->stats.width = f->width = w;
    f->stats.height = f->height = h;
    if (!waiting && f->viewer) vivid_send(f->viewer, 0, NULL, NULL);
}

bool vivid_feed_send(VividFeed *f, const VividFrameData *frame) {
    if (!f || !frame) return false;
    VividFrameData data = *frame;
    uint8_t *pixels = vv_frame_valid(&data) ? malloc((size_t)data.width * data.height * 4) : NULL;
    if (!pixels) return false;
    vv_frame_convert(&data, pixels);
    vv_lock(&f->lock);
    f->stats.sent++;
    f->stats.dropped += f->pixels != NULL;
    put(f, pixels, data.width, data.height);
    vv_unlock(&f->lock);
    return true;
}

void vivid_feed_clear(VividFeed *f) {
    if (!f) return;
    vv_lock(&f->lock);
    f->stats.dropped += f->pixels != NULL;
    put(f, NULL, 0, 0);
    vv_unlock(&f->lock);
}

VividFeedStats vivid_feed_stats(VividFeed *f) {
    VividFeedStats s = {0};
    if (!f) return s;
    vv_lock(&f->lock);
    s = f->stats;
    vv_unlock(&f->lock);
    return s;
}

VividImage vivid_feed_image(Vivid *ui, VividFeed *f) {
    if (!ui || !f) return (VividImage){0};
    vv_lock(&f->lock);
    if (f->viewer != ui->sender) {
        vivid_sender_free(f->viewer);
        f->viewer = vivid_sender(ui);
    }
    uint8_t *pixels = f->pixels;
    const unsigned w = f->width, h = f->height;
    const bool cleared = f->cleared;
    f->pixels = NULL;
    f->cleared = false;
    f->stats.shown += pixels != NULL;
    vv_unlock(&f->lock);
    if (cleared) vivid_image_drop(ui, f->key);
    return pixels ? vv_image_adopt(ui, f->key, w, h, pixels) : vivid_image(ui, f->key, 0, 0, NULL, 0);
}
