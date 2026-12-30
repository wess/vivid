#ifndef VIVID_TASK_DRAIN_H
#define VIVID_TASK_DRAIN_H

/* Worker threads have no event loop to drain Apple's temporary objects. */
#if defined(__APPLE__)
void *objc_autoreleasePoolPush(void);
void objc_autoreleasePoolPop(void *pool);
static inline void *vv_drain_open(void) { return objc_autoreleasePoolPush(); }
static inline void vv_drain_close(void *drain) { objc_autoreleasePoolPop(drain); }
#else
static inline void *vv_drain_open(void) { return 0; }
static inline void vv_drain_close(void *drain) { (void)drain; }
#endif

#endif
