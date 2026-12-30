#include "surface.h"
#include "../../task/thread.h"

#ifdef _WIN32
static VvLock lock = SRWLOCK_INIT;
#else
static VvLock lock = PTHREAD_MUTEX_INITIALIZER;
#endif
static VvParcel *waiting;
static uint64_t tickets;

uint64_t vv_parcel_send(const void *data, size_t bytes) {
    VvParcel *p = bytes <= SIZE_MAX - sizeof(*p) ? malloc(sizeof(*p) + bytes) : NULL;
    if (!p) return 0;
    memcpy(p + 1, data, bytes);
    p->bytes = bytes;
    vv_lock(&lock);
    p->ticket = ++tickets;
    p->next = waiting;
    waiting = p;
    const uint64_t ticket = p->ticket;
    vv_unlock(&lock);
    return ticket;
}

VvParcel *vv_parcel_take(uint64_t ticket) {
    vv_lock(&lock);
    VvParcel **at = &waiting;
    while (*at && (*at)->ticket != ticket) at = &(*at)->next;
    VvParcel *p = *at;
    if (p) *at = p->next;
    vv_unlock(&lock);
    return p;
}

void vv_parcel_drop(void *ticket) {
    uint64_t *t = ticket;
    if (*t) free(vv_parcel_take(*t));
    *t = 0;
}
