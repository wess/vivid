#ifndef VV_KIT_DEVTOOLS_STORE_H
#define VV_KIT_DEVTOOLS_STORE_H

#include "../../kit.h"
#include <vivid/kit/devtools.h>

typedef struct { uint64_t id; size_t bytes; } VvRecord;

typedef struct {
    VvRecord **items;
    unsigned first, count, most;
    size_t bytes, room;
} VvRing;
/* Takes the record. False when it is too large or memory ran out, and then it is gone. */
bool vv_dev_ring_push(VvRing *ring, VvRecord *record);
VvRecord *vv_dev_ring_at(const VvRing *ring, unsigned i);
VvRecord *vv_dev_ring_find(const VvRing *ring, uint64_t id, unsigned *at);
bool vv_dev_ring_replace(VvRing *ring, unsigned at, VvRecord *record);
void vv_dev_ring_clear(VvRing *ring);
void vv_dev_ring_free(VvRing *ring);

typedef struct { char *base; size_t used; } VvPack;
void *vv_dev_pack_room(VvPack *pack, size_t bytes);
const char *vv_dev_pack_text(VvPack *pack, const char *text, size_t most);
const VividDevPair *vv_dev_pack_pairs(VvPack *pack, const VividDevPair *pairs, size_t *count);
/* Fill returns the record, which is NULL in the first pass. */
typedef void (*VvFill)(VvPack *pack, const void *input, double time);
VvRecord *vv_dev_pack_record(VvFill fill, const void *input, double time);
const void *vv_dev_pack_frame(Vivid *ui, VvFill fill, const void *input, double time);

typedef struct { VvRecord head; VividDevLog log; double time; unsigned count; } VvLogRecord;
typedef struct { VvRecord head; VividDevRequest request; } VvRequestRecord;
typedef struct { VvRecord head; VividDevEvent event; } VvEventRecord;
typedef struct { VvRecord head; VividDevStorage storage; size_t total, size; } VvStorageRecord;

typedef struct { double start, build, gap; unsigned nodes; } VvFrameRecord;
enum { VV_DEV_FRAMES = 240, VV_DEV_DOMAINS = 64 };

typedef struct VvPanel VvPanel;
typedef struct VvDevWindow VvDevWindow;

typedef struct VvDev {
    VvProbe probe; /* First, because the hub's pointer is also this one. */
    VvHub *hub;
    void *lock;
    const void *thread; /* The UI thread. */
    double origin;
    /* Under the lock, because any thread may report. */
    VvRing logs, requests, events;
    VvStorageRecord *domains[VV_DEV_DOMAINS];
    unsigned domain_count;
    size_t domain_bytes, domain_room;
    uint64_t next;
    VividSender **senders;
    unsigned sender_count, sender_capacity;
    bool told;
    /* Only the UI thread uses the rest. */
    VvFrameRecord frames[VV_DEV_FRAMES];
    unsigned frame_first, frame_count;
    double frame_last;
    bool recording;
    VvPanel *panels;
    VvDevWindow *windows;
    uint64_t serial;
} VvDev;

VvDev *vv_dev(const Vivid *ui);
VvDev *vv_dev_make(Vivid *ui, VividDevLimits limits);
void vv_dev_lock(VvDev *dev);
void vv_dev_unlock(VvDev *dev);
/* The caller holds the lock. */
void vv_dev_tell(VvDev *dev);
double vv_dev_now(const VvDev *dev);
bool vv_dev_sender(VvDev *dev, Vivid *ui, VividSender **sender);
void vv_dev_sender_drop(VvDev *dev, VividSender *sender);
bool vv_dev_event_push(VvDev *dev, const VividDevEvent *event); /* Under the lock. */
void vv_dev_frame_push(VvDev *dev, const Vivid *ui, unsigned nodes);
double vv_dev_rate(const VvDev *dev);
void vv_dev_pace(const VvDev *dev, Vivid *ui);
static inline const VvFrameRecord *vv_dev_frame_at(const VvDev *dev, unsigned i) {
    return &dev->frames[(dev->frame_first + i) % VV_DEV_FRAMES];
}

const char *vv_dev_request_name(Vivid *ui, const char *url);
const char *vv_dev_request_domain(Vivid *ui, const char *url);
bool vv_dev_request_scheme(const char *url, size_t *bytes);

static inline bool vv_dev_request_failed(const VividDevRequest *r) {
    return r->state == VV_DEV_FAILED || r->status >= 400;
}

const char *vv_dev_number(Vivid *ui, double value, int places);
const char *vv_dev_bytes(Vivid *ui, uint64_t bytes);
const char *vv_dev_seconds(Vivid *ui, double seconds);
const char *vv_dev_clock(Vivid *ui, double seconds);
const char *vv_dev_count(Vivid *ui, size_t count, const char *one, const char *many);
const char *vv_dev_elide(Vivid *ui, const char *text, size_t most);
const char *vv_dev_place(Vivid *ui, VividDevSource source, bool whole);
bool vv_dev_has(const char *text, const char *part);

#endif
