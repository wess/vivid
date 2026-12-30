#include "store.h"

static void fill(VvPack *p, const void *input, double time) {
    VividDevEvent e = *(const VividDevEvent *)input;
    VvEventRecord *out = vv_dev_pack_room(p, sizeof(*out));
    e.name = vv_dev_pack_text(p, e.name ? e.name : "", 256);
    e.source.file = vv_dev_pack_text(p, e.source.file, 1024);
    if ((unsigned)e.band >= VV_DEV_BANDS) e.band = VV_DEV_WORK;
    if (!isfinite(e.start) || e.start < 0) e.start = time;
    if (!isfinite(e.duration) || e.duration < 0) e.duration = 0;
    if (out) *out = (VvEventRecord){.event = e};
}

bool vv_dev_event_push(VvDev *dev, const VividDevEvent *event) {
    VvRecord *record = vv_dev_pack_record(fill, event, vv_dev_now(dev));
    if (record) record->id = ++dev->next;
    return vv_dev_ring_push(&dev->events, record);
}

void vivid_dev_event(Vivid *ui, VividDevEvent event) {
    VvDev *dev = vv_dev(ui);
    if (!dev) return;
    vv_dev_lock(dev);
    if (vv_dev_event_push(dev, &event)) vv_dev_tell(dev);
    vv_dev_unlock(dev);
}

void vv_dev_frame_push(VvDev *dev, const Vivid *ui, unsigned nodes) {
    char name[64];
    const double start = vv_dev_now(dev) - ui->build_time;
    const VvFrameRecord frame = {start, ui->build_time,
        dev->frame_last > 0 ? start - dev->frame_last : 0, nodes};
    dev->frame_last = start;
    if (dev->frame_count == VV_DEV_FRAMES) dev->frame_first = (dev->frame_first + 1) % VV_DEV_FRAMES;
    else dev->frame_count++;
    dev->frames[(dev->frame_first + dev->frame_count - 1) % VV_DEV_FRAMES] = frame;
    snprintf(name, sizeof(name), "Frame with %u nodes", nodes);
    vv_dev_lock(dev);
    vv_dev_event_push(dev, &(VividDevEvent){.band = VV_DEV_FRAME, .name = name, .start = start,
        .duration = ui->build_time});
    vv_dev_unlock(dev);
}

double vv_dev_rate(const VvDev *dev) {
    static const double pause = 0.1;
    double sum = 0;
    unsigned count = 0;
    for (unsigned i = dev->frame_count > 60 ? dev->frame_count - 60 : 0; i < dev->frame_count; ++i) {
        const double gap = vv_dev_frame_at(dev, i)->gap;
        if (gap <= 0 || gap > pause) continue;
        sum += gap;
        count++;
    }
    return count > 1 ? count / sum : 0;
}
