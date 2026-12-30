#include "check.h"
#include <stdatomic.h>
#include <time.h>

enum { MANY = 40 };
typedef struct { unsigned asked, ready, failed, loading, sum, value; bool slow; double waited; } State;
static atomic_uint runs, freed, begun, stopped;

static void release(void *data) { atomic_fetch_add(&freed, 1); free(data); }
static void nap(void) { nanosleep(&(struct timespec){.tv_nsec = 1000000}, NULL); }

static void *twice(void *input) {
    const unsigned n = *(unsigned *)input;
    atomic_fetch_add(&runs, 1);
    unsigned *out = n ? malloc(sizeof(*out)) : NULL;
    if (out) *out = n * 2;
    return out;
}

static void *forever(void *input) {
    (void)input;
    atomic_fetch_add(&begun, 1);
    while (vivid_asset_wanted()) nap();
    atomic_fetch_add(&stopped, 1);
    return malloc(1);
}

static void view(Vivid *ui, const void *state) {
    State *s = (State *)(uintptr_t)state;
    s->ready = s->failed = s->loading = s->sum = 0;
    for (unsigned i = 0; i < s->asked; ++i) {
        const unsigned input = i ? i + s->value : 0;
        const VividAsset a = vivid_asset(ui, vivid_indexkey(vivid_key("asset"), i), twice, &input,
            sizeof(input), release);
        s->ready += a.stage == VV_ASSET_READY;
        s->failed += a.stage == VV_ASSET_FAILED;
        s->loading += a.stage == VV_ASSET_LOADING;
        if (a.data) s->sum += *(unsigned *)a.data;
    }
    if (s->slow) s->waited = vivid_asset(ui, vivid_key("slow"), forever, NULL, 0, release).waited;
}

static bool finish(Vivid *ui, const State *s) {
    for (unsigned i = 0; i < 5000; ++i) {
        vivid_poll(ui, i);
        if (vivid_changed(ui)) vivid_frame(ui, 100, 100, 1, i);
        if (!s->loading) return true;
        nap();
    }
    return false;
}

static void loads(void) {
    State s = {.asked = MANY};
    Vivid *ui = vivid_create(&(VividApp){.view = view}, &s);
    vivid_frame(ui, 100, 100, 1, 0);
    CHECK(s.ready + s.loading + s.failed == MANY);
    CHECK(finish(ui, &s) && s.ready == MANY - 1 && s.failed == 1 && s.sum == MANY * (MANY - 1));
    CHECK(atomic_load(&runs) == MANY);
    vivid_frame(ui, 100, 100, 1, 1);
    CHECK(s.ready == MANY - 1 && atomic_load(&runs) == MANY);
    s.value = 1;
    vivid_frame(ui, 100, 100, 1, 2);
    CHECK(finish(ui, &s) && atomic_load(&runs) == MANY * 2 - 1 &&
        s.sum == MANY * (MANY - 1) + 2 * (MANY - 1));
    CHECK(atomic_load(&freed) == MANY - 1);
    vivid_asset_drop(ui, vivid_indexkey(vivid_key("asset"), 3));
    vivid_frame(ui, 100, 100, 1, 3);
    CHECK(finish(ui, &s) && atomic_load(&runs) == MANY * 2 && s.ready == MANY - 1);
    s.asked = 0;
    vivid_frame(ui, 100, 100, 1, 4);
    CHECK(atomic_load(&freed) == 2 * (MANY - 1) + 1);
    vivid_destroy(ui);
}

static void unwanted(void) {
    atomic_store(&freed, 0);
    State s = {.slow = true};
    Vivid *ui = vivid_create(&(VividApp){.view = view}, &s);
    vivid_frame(ui, 100, 100, 1, 0);
    vivid_frame(ui, 100, 100, 1, 2);
    CHECK(s.waited == 2);
    while (!atomic_load(&begun)) nap();
    s.slow = false;
    vivid_frame(ui, 100, 100, 1, 3);
    for (unsigned i = 0; i < 5000 && !atomic_load(&freed); ++i) nap();
    CHECK(atomic_load(&stopped) == 1 && atomic_load(&freed) == 1);
    s.slow = true;
    s.asked = MANY;
    vivid_frame(ui, 100, 100, 1, 4);
    vivid_destroy(ui);
    CHECK(atomic_load(&stopped) <= 2);
    CHECK(vivid_asset_wanted());
    CHECK(vivid_asset(NULL, 1, twice, NULL, 0, NULL).stage == VV_ASSET_FAILED);
}

int main(void) {
    loads();
    unwanted();
    return REPORT("asset");
}
