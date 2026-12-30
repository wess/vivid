#include "../internal.h"
#include <vivid/memo.h>

typedef struct {
    uint64_t version;
    bool ready;
    void (*drop)(void *);
    _Alignas(16) unsigned char data[];
} Memo;

static void clear(void *state) {
    Memo *m = state;
    if (m->ready && m->drop) m->drop(m->data);
    m->ready = false;
}

const void *vivid_memo(Vivid *ui, VividKey key, uint64_t version, size_t bytes, VividCompute compute,
                       const void *context, void (*drop)(void *)) {
    if (!compute || !bytes || bytes > SIZE_MAX / 2) return NULL;
    Memo *m = vivid_state(ui, vivid_subkey(key, "memo"), sizeof(Memo) + bytes, clear);
    if (!m) return NULL;
    if (!m->ready || m->version != version) {
        clear(m);
        memset(m->data, 0, bytes);
        compute(m->data, context);
        m->version = version;
        m->drop = drop;
        m->ready = true;
    }
    return m->data;
}

uint64_t vivid_hash(const void *data, size_t bytes) { return data ? vv_hash(0, data, bytes) : 0; }

bool vivid_watch(Vivid *ui, VividKey key, uint64_t value) {
    typedef struct { uint64_t value; bool ready; } Watch;
    Watch *w = vivid_state(ui, vivid_subkey(key, "watch"), sizeof(*w), NULL);
    if (!w) return true;
    const bool changed = !w->ready || w->value != value;
    *w = (Watch){value, true};
    return changed;
}

void vivid_provide(Vivid *ui, VividId node, const char *name, const void *value) {
    if (!ui || !ui->building || !name || node > ui->count) return;
    VvGift *gift = vv_alloc(&ui->arena, sizeof(*gift));
    if (!gift) return;
    *gift = (VvGift){ui->gifts, node, vivid_key(name), value};
    ui->gifts = gift;
}

const void *vivid_context(const Vivid *ui, VividId node, const char *name) {
    if (!ui || !name || !ui->building || node > ui->count) return NULL;
    const VividKey key = vivid_key(name);
    bool any = false;
    for (const VvGift *g = ui->gifts; g; g = g->next) any |= g->key == key;
    for (; any; node = ui->nodes[node].parent) {
        for (const VvGift *g = ui->gifts; g; g = g->next)
            if (g->node == node && g->key == key) return g->value;
        if (!node) break;
    }
    return NULL;
}
