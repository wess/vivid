#include "../internal.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <sched.h>
#include <time.h>
#endif

double vv_now(void) {
#if defined(_WIN32)
    LARGE_INTEGER clock, frequency;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&clock);
    return (double)clock.QuadPart / (double)frequency.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
#endif
}

void vv_pause(void) {
#if defined(_WIN32)
    SwitchToThread();
#else
    sched_yield();
#endif
}

void vv_sleep(unsigned ms) {
#if defined(_WIN32)
    Sleep(ms);
#else
    nanosleep(&(struct timespec){.tv_sec = ms / 1000, .tv_nsec = (long)(ms % 1000) * 1000000}, NULL);
#endif
}
