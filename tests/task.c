#include "check.h"
#include "../src/internal.h"
#include <pthread.h>
#include <stdatomic.h>
#include <time.h>

enum { THREADS = 8, EACH = 2000 };
typedef struct { unsigned messages, sum, timers[4], results, empty; } State;
static atomic_uint dropped;

static void drop(void *data) { atomic_fetch_add(&dropped, 1); free(data); }
static void view(Vivid *ui, const void *s) { (void)s; VV_NODE(ui, VV_ROOT, .width = 10, .height = 10); }
static bool update(void *data, VividEvent e) {
    State *s = data;
    if (e.kind == VV_TIMER) s->timers[e.action]++;
    if (e.kind == VV_MESSAGE && e.action == 1) { s->messages++; s->sum += *(unsigned *)e.data; }
    if (e.kind == VV_MESSAGE && e.action == 2) {
        if (e.data) s->results += *(unsigned *)e.data; else s->empty++;
    }
    return true;
}

typedef struct { Vivid *ui; VividSender *sender; } Job;
static void *post(void *data) {
    const Job *job = data;
    for (unsigned i = 0; i < EACH; ++i) {
        unsigned *value = malloc(sizeof(*value));
        *value = i;
        if (job->ui) vivid_post(job->ui, 1, value, drop);
        else vivid_send(job->sender, 1, value, drop);
        if (job->ui && i % 64 == 0) vivid_wake(job->ui);
    }
    return NULL;
}

static void *square(void *input) {
    const unsigned n = *(unsigned *)input;
    free(input);
    if (!n) return NULL;
    unsigned *out = malloc(sizeof(*out));
    *out = n * n;
    return out;
}

static atomic_bool hang;
static atomic_uint hanging, most;
static void *stuck(void *input) {
    const unsigned now = atomic_fetch_add(&hanging, 1) + 1;
    unsigned seen = atomic_load(&most);
    while (now > seen && !atomic_compare_exchange_weak(&most, &seen, now)) {}
    while (atomic_load(&hang)) nanosleep(&(struct timespec){.tv_nsec = 1000000}, NULL);
    atomic_fetch_sub(&hanging, 1);
    return square(input);
}

static unsigned *number(unsigned n) {
    unsigned *out = malloc(sizeof(*out));
    *out = n;
    return out;
}

static void slow(void) {
    State s = {0};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, &s);
    atomic_store(&hang, true);
    for (unsigned i = 0; i < 40; ++i) CHECK(vv_spawn(ui, stuck, number(1), 2, free, true));
    for (unsigned i = 0; i < 40; ++i) CHECK(vivid_spawn(ui, square, number(2), 2, free));
    for (unsigned i = 0; i < 5000 && s.results < 160; ++i) {
        nanosleep(&(struct timespec){.tv_nsec = 1000000}, NULL);
        vivid_poll(ui, i);
    }
    CHECK(s.results == 160);
    CHECK(atomic_load(&hanging) <= 4);
    atomic_store(&hang, false);
    for (unsigned i = 0; i < 5000 && s.results < 200; ++i) {
        nanosleep(&(struct timespec){.tv_nsec = 1000000}, NULL);
        vivid_poll(ui, 5000 + i);
    }
    CHECK(s.results == 200 && atomic_load(&most) == 4);
    atomic_store(&hang, true);
    for (unsigned i = 0; i < 20; ++i) CHECK(vv_spawn(ui, stuck, number(1), 2, free, i % 3 != 0));
    atomic_store(&hang, false);
    vivid_destroy(ui);
}

static void posts(void) {
    State s = {0};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, &s);
    pthread_t threads[THREADS];
    Job job = {.ui = ui};
    atomic_store(&dropped, 0);
    for (unsigned i = 0; i < THREADS; ++i) pthread_create(&threads[i], NULL, post, &job);
    for (unsigned i = 0; i < 200; ++i) vivid_poll(ui, i);
    for (unsigned i = 0; i < THREADS; ++i) pthread_join(threads[i], NULL);
    vivid_poll(ui, 1000);
    CHECK(s.messages == THREADS * EACH && s.sum == THREADS * (EACH * (EACH - 1) / 2));
    CHECK(atomic_load(&dropped) == THREADS * EACH);
    vivid_destroy(ui);
}

static void closing(void) {
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, &(State){0});
    pthread_t threads[THREADS];
    Job job = {.sender = vivid_sender(ui)};
    atomic_store(&dropped, 0);
    for (unsigned i = 0; i < THREADS; ++i) pthread_create(&threads[i], NULL, post, &job);
    vivid_poll(ui, 1);
    vivid_destroy(ui);
    for (unsigned i = 0; i < THREADS; ++i) pthread_join(threads[i], NULL);
    vivid_sender_free(job.sender);
    CHECK(atomic_load(&dropped) == THREADS * EACH);
}

static void timers(void) {
    State s = {0};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, &s);
    double now = 10;
    vivid_frame(ui, 100, 100, 1, now);
    vivid_frame(ui, 100, 100, 1, now);
    CHECK(!isfinite(vivid_deadline(ui)) && !vivid_changed(ui));
    vivid_timer(ui, 1, 1, false);
    vivid_timer(ui, 2, 0.5, true);
    NEAR(vivid_deadline(ui), 10.5);
    vivid_poll(ui, 10.4);
    CHECK(!s.timers[1] && !s.timers[2]);
    vivid_poll(ui, 10.6);
    vivid_poll(ui, 11.1);
    CHECK(s.timers[1] == 1 && s.timers[2] == 2);
    vivid_poll(ui, 100);
    CHECK(s.timers[2] == 3 && vivid_deadline(ui) > 100);
    vivid_timer(ui, 1, 5, false);
    vivid_timer(ui, 1, 50, false);
    vivid_timer_stop(ui, 2);
    vivid_poll(ui, 120);
    CHECK(s.timers[1] == 1 && s.timers[2] == 3);
    vivid_destroy(ui);
}

static void work(void) {
    State s = {0};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, &s);
    unsigned expected = 0;
    for (unsigned i = 0; i < 100; ++i) {
        unsigned *value = malloc(sizeof(*value));
        *value = i;
        expected += i * i;
        CHECK(vivid_spawn(ui, square, value, 2, free));
    }
    for (unsigned i = 0; i < 5000 && s.results < expected; ++i) {
        vivid_poll(ui, i);
        const struct timespec pause = {0, 1000000};
        nanosleep(&pause, NULL);
    }
    CHECK(s.results == expected && s.empty == 1);
    for (unsigned i = 0; i < 50; ++i) {
        unsigned *value = malloc(sizeof(*value));
        *value = i;
        vivid_spawn(ui, square, value, 2, free);
    }
    vivid_destroy(ui);
}

int main(void) {
    posts();
    slow();
    closing();
    timers();
    work();
    return REPORT("task");
}
