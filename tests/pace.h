#ifndef VIVID_PACE_H
#define VIVID_PACE_H
#include <time.h>

#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
#define SLOW 20
#elif defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer)
#define SLOW 20
#endif
#endif
#ifndef SLOW
#define SLOW 1
#endif

/* Compared with a current machine. An emulator needs many times longer for floating point. */
static inline double pace(void) {
    enum { STEPS = 5000000 };
    volatile float feed = 0.37f;
    float sum = 0;
    const clock_t from = clock();
    for (unsigned i = 0; i < STEPS; ++i) sum = sum * 0.5f + feed;
    feed = sum;
    const double ns = (double)(clock() - from) / CLOCKS_PER_SEC * 1e9 / STEPS;
    return ns > 1.5 ? ns / 1.5 : 1;
}
#endif
