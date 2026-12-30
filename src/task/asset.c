#include "../internal.h"

/* The view and the job share a load, and the last one frees it. */
typedef struct {
    atomic_int references, stage;
    atomic_bool unwanted;
    VividWork work;
    void (*drop)(void *);
    void *input, *result;
} Load;

typedef struct {
    Load *load;
    uint64_t source;
    double started;
} Entry;

static _Thread_local const Load *current;

static void release(Load *l) {
    if (!l || atomic_fetch_sub_explicit(&l->references, 1, memory_order_acq_rel) != 1) return;
    if (l->result && l->drop) l->drop(l->result);
    free(l->input);
    free(l);
}

static void *run(void *data) {
    Load *l = data;
    if (!atomic_load(&l->unwanted)) {
        current = l;
        l->result = l->work(l->input);
        current = NULL;
    }
    atomic_store_explicit(&l->stage, l->result ? VV_ASSET_READY : VV_ASSET_FAILED, memory_order_release);
    release(l);
    return NULL;
}

static void forget(void *state) {
    Entry *e = state;
    if (e->load) atomic_store(&e->load->unwanted, true);
    release(e->load);
    *e = (Entry){0};
}

static Load *start(Vivid *ui, VividWork work, const void *input, size_t bytes,
                   void (*drop)(void *), bool slow) {
    Load *l = calloc(1, sizeof(*l));
    void *copy = l ? malloc(bytes ? bytes : 1) : NULL;
    if (!copy) { free(l); return NULL; }
    if (bytes) memcpy(copy, input, bytes);
    atomic_init(&l->references, 2);
    atomic_init(&l->stage, VV_ASSET_LOADING);
    atomic_init(&l->unwanted, false);
    l->work = work;
    l->drop = drop;
    l->input = copy;
    if (!vv_spawn(ui, run, l, 0, NULL, slow)) run(l);
    return l;
}

VividAsset vivid_asset(Vivid *ui, VividKey key, VividWork work, const void *input, size_t bytes,
                       void (*drop)(void *)) {
    return vv_asset(ui, key, work, input, bytes, drop, false);
}

VividAsset vv_asset(Vivid *ui, VividKey key, VividWork work, const void *input, size_t bytes,
                    void (*drop)(void *), bool slow) {
    const VividAsset failed = {.stage = VV_ASSET_FAILED};
    if (!ui || !key || !work || (bytes && !input)) return failed;
    Entry *e = vivid_state(ui, vivid_subkey(key, "asset"), sizeof(*e), forget);
    if (!e) return failed;
    const uint64_t source = vv_hash(vv_hash(bytes, &work, sizeof(work)), input, bytes);
    if (e->load && e->source != source) forget(e);
    if (!e->load) *e = (Entry){start(ui, work, input, bytes, drop, slow), source, vv_clock(ui)};
    if (!e->load) return failed;
    const VividAssetStage stage = (VividAssetStage)atomic_load_explicit(&e->load->stage,
        memory_order_acquire);
    if (stage == VV_ASSET_LOADING) ui->loading++;
    return (VividAsset){stage, stage == VV_ASSET_READY ? e->load->result : NULL,
        fmax(0, vv_clock(ui) - e->started)};
}

void vivid_asset_drop(Vivid *ui, VividKey key) {
    if (!ui || !key) return;
    Entry *e = vivid_state(ui, vivid_subkey(key, "asset"), sizeof(*e), forget);
    if (e) forget(e);
}

void vivid_fetcher(Vivid *ui, VividFetcher fetcher, void *context) {
    if (!ui) return;
    ui->hub->fetcher.fetch = fetcher;
    ui->hub->fetcher.context = context;
}

bool vivid_asset_wanted(void) { return !current || !atomic_load(&current->unwanted); }

const atomic_bool *vv_asset_cancel(void) { return current ? &current->unwanted : NULL; }
