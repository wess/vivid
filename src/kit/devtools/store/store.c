#include "store.h"
#include "../../../task/thread.h"
#include "../devtools.h"

static _Thread_local char here;

VvDev *vv_dev(const Vivid *ui) {
    return ui ? (VvDev *)(void *)atomic_load_explicit(&ui->hub->probe, memory_order_acquire) : NULL;
}

void vv_dev_lock(VvDev *dev) { vv_lock(dev->lock); }
void vv_dev_unlock(VvDev *dev) { vv_unlock(dev->lock); }
double vv_dev_now(const VvDev *dev) { return vv_now() - dev->origin; }

static void clear(VvDev *dev) {
    vv_dev_ring_clear(&dev->logs);
    vv_dev_ring_clear(&dev->requests);
    vv_dev_ring_clear(&dev->events);
}

static void close(VvProbe *probe) {
    VvDev *dev = (VvDev *)(void *)probe;
    vv_dev_windows_free(dev);
    vv_dev_ring_free(&dev->logs);
    vv_dev_ring_free(&dev->requests);
    vv_dev_ring_free(&dev->events);
    for (unsigned i = 0; i < dev->domain_count; ++i) free(dev->domains[i]);
    free(dev->senders);
    vv_lock_close(dev->lock);
    free(dev->lock);
    free(dev);
}

static unsigned limit(unsigned value, unsigned fallback) {
    enum { MOST = 1000000 };
    return !value ? fallback : value > MOST ? MOST : value;
}

VvDev *vv_dev_make(Vivid *ui, VividDevLimits l) {
    VvDev *dev = vv_dev(ui);
    if (dev || !ui) return dev;
    dev = calloc(1, sizeof(*dev));
    VvLock *lock = malloc(sizeof(*lock));
    if (!dev || !lock) { free(dev); free(lock); return NULL; }
    vv_lock_open(lock);
    const size_t room = l.bytes ? l.bytes : 4 * 1024 * 1024;
    dev->probe = (VvProbe){vv_dev_here, vv_dev_given, vv_dev_view, vv_dev_frame, close};
    dev->hub = ui->hub;
    dev->lock = lock;
    dev->thread = &here;
    dev->origin = vv_now();
    dev->logs = (VvRing){.most = limit(l.logs, 1000), .room = room};
    dev->requests = (VvRing){.most = limit(l.requests, 1000), .room = room};
    dev->events = (VvRing){.most = limit(l.events, 4000), .room = room};
    dev->domain_room = room;
    atomic_store_explicit(&ui->hub->probe, &dev->probe, memory_order_release);
    return dev;
}

/* A report made inside a view must not cause a frame, because that frame would report again. */
static bool building(const VvDev *dev) {
    if (&here != dev->thread) return false;
    for (unsigned i = 0; i < dev->hub->window_count; ++i) if (dev->hub->windows[i]->building) return true;
    return false;
}

void vv_dev_tell(VvDev *dev) {
    if (dev->told || !dev->sender_count || building(dev)) return;
    dev->told = true;
    for (unsigned i = 0; i < dev->sender_count; ++i) vivid_send(dev->senders[i], 0, NULL, NULL);
}

bool vv_dev_sender(VvDev *dev, Vivid *ui, VividSender **sender) {
    vv_dev_lock(dev);
    const bool room = vv_reserve((void **)&dev->senders, &dev->sender_capacity, (size_t)dev->sender_count + 1,
                                 sizeof(*dev->senders), 1024);
    if (room) dev->senders[dev->sender_count++] = *sender = vivid_sender(ui);
    vv_dev_unlock(dev);
    return room;
}

void vv_dev_sender_drop(VvDev *dev, VividSender *sender) {
    vv_dev_lock(dev);
    for (unsigned i = 0; i < dev->sender_count; ++i) {
        if (dev->senders[i] != sender) continue;
        dev->senders[i] = dev->senders[--dev->sender_count];
        vivid_sender_free(sender);
        break;
    }
    vv_dev_unlock(dev);
}

bool vivid_dev_start(Vivid *ui, VividDevLimits limits) { return vv_dev_make(ui, limits) != NULL; }
bool vivid_dev_started(const Vivid *ui) { return vv_dev(ui) != NULL; }
double vivid_dev_time(const Vivid *ui) {
    const VvDev *dev = vv_dev(ui);
    return dev ? vv_dev_now(dev) : 0;
}

bool vivid_dev_recording(const Vivid *ui) {
    const VvDev *dev = vv_dev(ui);
    return dev && dev->recording;
}

void vivid_dev_clear(Vivid *ui) {
    VvDev *dev = vv_dev(ui);
    if (!dev) return;
    vv_dev_lock(dev);
    clear(dev);
    if (&here == dev->thread) dev->frame_count = 0;
    vv_dev_tell(dev);
    vv_dev_unlock(dev);
}
