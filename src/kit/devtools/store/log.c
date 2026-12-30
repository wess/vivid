#include "store.h"

#include <limits.h>

enum { MESSAGE = 16 * 1024 };

static void fill(VvPack *p, const void *input, double time) {
    const VividDevLog *in = input;
    VividDevLog log = *in;
    VvLogRecord *out = vv_dev_pack_room(p, sizeof(*out));
    log.message = vv_dev_pack_text(p, in->message ? in->message : "", MESSAGE);
    log.details = vv_dev_pack_pairs(p, in->details, &log.detail_count);
    log.source.file = vv_dev_pack_text(p, in->source.file, 1024);
    if ((unsigned)log.level >= VV_DEV_LEVELS) log.level = VV_DEV_LOG;
    if (out) *out = (VvLogRecord){.log = log, .time = time, .count = 1};
}

static bool equal(const char *a, const char *b) { return a == b || (a && b && !strcmp(a, b)); }

static bool same(const VividDevLog *a, const VividDevLog *b) {
    if (a->level != b->level || a->detail_count != b->detail_count || a->source.line != b->source.line ||
        !equal(a->message, b->message) || !equal(a->source.file, b->source.file)) return false;
    for (size_t i = 0; i < a->detail_count; ++i)
        if (!equal(a->details[i].name, b->details[i].name) ||
                !equal(a->details[i].value, b->details[i].value)) return false;
    return true;
}

void vivid_dev_log(Vivid *ui, VividDevLog log) {
    VvDev *dev = vv_dev(ui);
    if (!dev) return;
    const double now = vv_dev_now(dev);
    VvLogRecord *record = (VvLogRecord *)(void *)vv_dev_pack_record(fill, &log, now);
    if (!record) return;
    vv_dev_lock(dev);
    VvLogRecord *last = dev->logs.count ? (VvLogRecord *)(void *)vv_dev_ring_at(&dev->logs,
        dev->logs.count - 1) : NULL;
    if (last && same(&last->log, &record->log)) {
        if (last->count < UINT_MAX) last->count++;
        last->time = now;
        free(record);
    } else {
        record->head.id = ++dev->next;
        vv_dev_ring_push(&dev->logs, &record->head);
    }
    vv_dev_tell(dev);
    vv_dev_unlock(dev);
}

size_t vivid_dev_logs(Vivid *ui, VividDevLogged *logs, size_t capacity) {
    VvDev *dev = vv_dev(ui);
    if (!dev) return 0;
    vv_dev_lock(dev);
    const size_t total = dev->logs.count;
    for (size_t i = 0; logs && i < total && i < capacity; ++i) {
        const VvLogRecord *r = (const VvLogRecord *)(void *)vv_dev_ring_at(&dev->logs,
            (unsigned)(total - 1 - i));
        const VvLogRecord *copy = vv_dev_pack_frame(ui, fill, &r->log, r->time);
        logs[i] = (VividDevLogged){.log = copy ? copy->log : (VividDevLog){.level = r->log.level,
            .message = ""}, .time = r->time, .count = r->count};
    }
    vv_dev_unlock(dev);
    return total;
}
