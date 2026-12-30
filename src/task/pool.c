#include "../internal.h"
#include "drain.h"
#include "thread.h"

/* Downloads mostly wait, so they never take the last threads. */
enum { THREADS = 6, SLOW = 4, IDLE = 5000 };

typedef struct Job {
    struct Job *next;
    VividWork work;
    void *input;
    unsigned action;
    void (*drop)(void *);
    VividSender *sender;
    bool slow;
} Job;

typedef enum { SLOT_FREE, SLOT_LIVE, SLOT_DONE } Slot;

struct VvPool {
    VvLock lock;
    VvSignal signal;
    Job *first, *last;
    VvThread threads[THREADS];
    Slot slots[THREADS];
    unsigned idle, slow;
    bool closing;
};

typedef struct { VvPool *pool; unsigned slot; } Start;

/* Called with the lock held. */
static Job *next(VvPool *pool, bool take) {
    Job *before = NULL, *job = pool->first;
    while (job && job->slow && pool->slow >= SLOW) { before = job; job = job->next; }
    if (!job || !take) return job;
    if (before) before->next = job->next;
    else pool->first = job->next;
    if (pool->last == job) pool->last = before;
    pool->slow += job->slow;
    return job;
}

static VV_THREAD run(void *data) {
    const Start start = *(Start *)data;
    VvPool *pool = start.pool;
    free(data);
    vv_lock(&pool->lock);
    for (;;) {
        Job *job;
        while (!(job = next(pool, true)) && !(pool->closing && !pool->first)) {
            pool->idle++;
            const bool woken = vv_signal_wait(&pool->signal, &pool->lock, IDLE);
            pool->idle--;
            if (!woken && !next(pool, false)) goto done;
        }
        if (!job) break;
        const bool slow = job->slow;
        vv_unlock(&pool->lock);
        void *drain = vv_drain_open();
        void *result = job->work(job->input);
        vv_drain_close(drain);
        vivid_send(job->sender, job->action, result, job->drop);
        vivid_sender_free(job->sender);
        free(job);
        vv_lock(&pool->lock);
        if (!slow) continue;
        pool->slow--;
        vv_signal_one(&pool->signal);
    }
done:
    pool->slots[start.slot] = SLOT_DONE;
    vv_unlock(&pool->lock);
    return VV_THREAD_END;
}

static VvPool *create(void) {
    VvPool *pool = calloc(1, sizeof(*pool));
    if (!pool) return NULL;
    vv_lock_open(&pool->lock);
    vv_signal_open(&pool->signal);
    return pool;
}

static bool grow(VvPool *pool) {
    unsigned live = 0, at = THREADS;
    for (unsigned i = 0; i < THREADS; ++i) {
        if (pool->slots[i] == SLOT_LIVE) { live++; continue; }
        if (pool->slots[i] == SLOT_DONE) { vv_join(pool->threads[i]); pool->slots[i] = SLOT_FREE; }
        at = i;
    }
    unsigned ready = 0, slow = pool->slow;
    for (const Job *job = pool->first; job && ready <= pool->idle; job = job->next)
        ready += !job->slow || slow++ < SLOW;
    if (pool->idle >= ready || at == THREADS) return live > 0;
    Start *start = malloc(sizeof(*start));
    if (!start) return live > 0;
    *start = (Start){pool, at};
    if (!vv_thread(&pool->threads[at], run, start)) { free(start); return live > 0; }
    pool->slots[at] = SLOT_LIVE;
    return true;
}

bool vivid_spawn(Vivid *ui, VividWork work, void *input, unsigned action, void (*drop)(void *)) {
    return vv_spawn(ui, work, input, action, drop, false);
}

bool vv_spawn(Vivid *ui, VividWork work, void *input, unsigned action, void (*drop)(void *), bool slow) {
    if (!ui || !work) return false;
    if (!ui->hub->pool && !(ui->hub->pool = create())) return false;
    VvPool *pool = ui->hub->pool;
    Job *job = malloc(sizeof(*job));
    if (!job) return false;
    *job = (Job){.work = work, .input = input, .action = action, .drop = drop,
        .sender = vivid_sender(ui), .slow = slow};
    vv_lock(&pool->lock);
    Job *before = pool->last;
    if (before) before->next = job;
    else pool->first = job;
    pool->last = job;
    const bool ok = grow(pool);
    if (!ok) {
        if (before) before->next = NULL;
        else pool->first = NULL;
        pool->last = before;
    }
    vv_signal_one(&pool->signal);
    vv_unlock(&pool->lock);
    if (!ok) { vivid_sender_free(job->sender); free(job); }
    return ok;
}

/* Finishes the queued work, because its input may own memory. */
void vv_pool_free(VvPool *pool) {
    if (!pool) return;
    Slot slots[THREADS];
    vv_lock(&pool->lock);
    pool->closing = true;
    memcpy(slots, pool->slots, sizeof(slots));
    vv_signal_all(&pool->signal);
    vv_unlock(&pool->lock);
    for (unsigned i = 0; i < THREADS; ++i) if (slots[i] != SLOT_FREE) vv_join(pool->threads[i]);
    vv_signal_close(&pool->signal);
    vv_lock_close(&pool->lock);
    free(pool);
}
