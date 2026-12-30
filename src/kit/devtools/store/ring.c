#include "store.h"

static unsigned place(const VvRing *r, unsigned i) { return (r->first + i) % r->most; }

static void shift(VvRing *r) {
    VvRecord *old = r->items[r->first];
    r->bytes -= old->bytes;
    r->first = (r->first + 1) % r->most;
    r->count--;
    free(old);
}

bool vv_dev_ring_push(VvRing *r, VvRecord *record) {
    if (!record) return false;
    if (!r->items && r->most) r->items = calloc(r->most, sizeof(*r->items));
    if (!r->items || record->bytes > r->room) { free(record); return false; }
    while (r->count && (r->count == r->most || r->bytes + record->bytes > r->room)) shift(r);
    r->items[place(r, r->count++)] = record;
    r->bytes += record->bytes;
    return true;
}

VvRecord *vv_dev_ring_at(const VvRing *r, unsigned i) { return i < r->count ? r->items[place(r, i)] : NULL; }

VvRecord *vv_dev_ring_find(const VvRing *r, uint64_t id, unsigned *at) {
    unsigned low = 0, high = r->count;
    while (low < high) {
        const unsigned middle = low + (high - low) / 2;
        if (vv_dev_ring_at(r, middle)->id < id) low = middle + 1;
        else high = middle;
    }
    VvRecord *found = vv_dev_ring_at(r, low);
    if (!found || found->id != id) return NULL;
    if (at) *at = low;
    return found;
}

bool vv_dev_ring_replace(VvRing *r, unsigned at, VvRecord *record) {
    VvRecord *old = vv_dev_ring_at(r, at);
    if (!old || !record || record->bytes > r->room) { free(record); return false; }
    r->bytes += record->bytes;
    r->bytes -= old->bytes;
    r->items[place(r, at)] = record;
    free(old);
    while (r->bytes > r->room && r->items[r->first] != record) shift(r);
    while (r->bytes > r->room && r->count > 1) {
        VvRecord *last = r->items[place(r, --r->count)];
        r->bytes -= last->bytes;
        free(last);
    }
    return true;
}

void vv_dev_ring_clear(VvRing *r) {
    while (r->count) shift(r);
    r->first = 0;
}

void vv_dev_ring_free(VvRing *r) {
    vv_dev_ring_clear(r);
    free(r->items);
    r->items = NULL;
}
