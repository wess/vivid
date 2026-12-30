#ifndef VIVID_THREAD_H
#define VIVID_THREAD_H

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
typedef SRWLOCK VvLock;
typedef CONDITION_VARIABLE VvSignal;
typedef HANDLE VvThread;
#define VV_THREAD DWORD WINAPI
#define VV_THREAD_END 0
static inline void vv_lock_open(VvLock *l) { InitializeSRWLock(l); }
static inline void vv_lock_close(VvLock *l) { (void)l; }
static inline void vv_lock(VvLock *l) { AcquireSRWLockExclusive(l); }
static inline void vv_unlock(VvLock *l) { ReleaseSRWLockExclusive(l); }
static inline void vv_signal_open(VvSignal *s) { InitializeConditionVariable(s); }
static inline void vv_signal_close(VvSignal *s) { (void)s; }
static inline void vv_signal_one(VvSignal *s) { WakeConditionVariable(s); }
static inline void vv_signal_all(VvSignal *s) { WakeAllConditionVariable(s); }
static inline bool vv_signal_wait(VvSignal *s, VvLock *l, unsigned ms) {
    return SleepConditionVariableSRW(s, l, ms, 0) != 0;
}

static inline bool vv_thread(VvThread *t, LPTHREAD_START_ROUTINE run, void *data) {
    *t = CreateThread(NULL, 0, run, data, 0, NULL);
    return *t != NULL;
}

static inline void vv_join(VvThread t) { WaitForSingleObject(t, INFINITE); CloseHandle(t); }
#else
#include <pthread.h>
#include <time.h>
typedef pthread_mutex_t VvLock;
typedef pthread_cond_t VvSignal;
typedef pthread_t VvThread;
#define VV_THREAD void *
#define VV_THREAD_END NULL
static inline void vv_lock_open(VvLock *l) { pthread_mutex_init(l, NULL); }
static inline void vv_lock_close(VvLock *l) { pthread_mutex_destroy(l); }
static inline void vv_lock(VvLock *l) { pthread_mutex_lock(l); }
static inline void vv_unlock(VvLock *l) { pthread_mutex_unlock(l); }
static inline void vv_signal_open(VvSignal *s) { pthread_cond_init(s, NULL); }
static inline void vv_signal_close(VvSignal *s) { pthread_cond_destroy(s); }
static inline void vv_signal_one(VvSignal *s) { pthread_cond_signal(s); }
static inline void vv_signal_all(VvSignal *s) { pthread_cond_broadcast(s); }
static inline bool vv_signal_wait(VvSignal *s, VvLock *l, unsigned ms) {
    struct timespec until;
    clock_gettime(CLOCK_REALTIME, &until);
    until.tv_sec += ms / 1000;
    until.tv_nsec += (long)(ms % 1000) * 1000000;
    if (until.tv_nsec >= 1000000000) { until.tv_nsec -= 1000000000; until.tv_sec++; }
    return pthread_cond_timedwait(s, l, &until) == 0;
}

static inline bool vv_thread(VvThread *t, void *(*run)(void *), void *data) {
    return pthread_create(t, NULL, run, data) == 0;
}

static inline void vv_join(VvThread t) { pthread_join(t, NULL); }
#endif

#endif
