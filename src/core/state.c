#include "../internal.h"

static VvState *slot(VvState *states, unsigned capacity, VividKey key) {
    for (unsigned i = (unsigned)vv_mix(key) & (capacity - 1);; i = (i + 1) & (capacity - 1))
        if (!states[i].key || states[i].key == key) return &states[i];
}

static bool resize(Vivid *ui, unsigned capacity) {
    VvState *states = calloc(capacity, sizeof(*states));
    if (!states) return false;
    for (unsigned i = 0; i < ui->state_capacity; ++i)
        if (ui->states[i].key) *slot(states, capacity, ui->states[i].key) = ui->states[i];
    free(ui->states);
    ui->states = states;
    ui->state_capacity = capacity;
    return true;
}

static void release(VvState *s) {
    if (s->drop) s->drop(s->data);
    free(s->data);
}

void *vivid_state(Vivid *ui, VividKey key, size_t bytes, void (*drop)(void *)) {
    if (!ui || !key || !bytes) return NULL;
    if ((ui->state_count + 1) * 2 > ui->state_capacity &&
        !resize(ui, ui->state_capacity ? ui->state_capacity * 2 : 32)) return NULL;
    VvState *s = slot(ui->states, ui->state_capacity, key);
    if (s->key && s->bytes != bytes) {
        release(s);
        s->data = calloc(1, bytes);
    } else if (!s->key) {
        s->data = calloc(1, bytes);
        if (s->data) ui->state_count++;
    }
    if (!s->data) {
        if (s->key) { s->bytes = 0; s->drop = NULL; }
        return NULL;
    }
    s->key = key;
    s->bytes = bytes;
    s->drop = drop;
    s->seen = ui->frame;
    return s->data;
}

void vv_state_sweep(Vivid *ui) {
    unsigned stale = 0;
    for (unsigned i = 0; i < ui->state_capacity; ++i)
        stale += ui->states[i].key && ui->states[i].seen != ui->frame;
    if (!stale) return;
    /* Drop runs last, because it may call back into Vivid. */
    VvState *old = ui->states;
    const unsigned capacity = ui->state_capacity;
    unsigned next = 32;
    while (next < (ui->state_count - stale + 1) * 2) next *= 2;
    VvState *states = calloc(next, sizeof(*states));
    if (!states) return;
    ui->states = states;
    ui->state_capacity = next;
    ui->state_count -= stale;
    for (unsigned i = 0; i < capacity; ++i)
        if (old[i].key && old[i].seen == ui->frame) *slot(states, next, old[i].key) = old[i];
    for (unsigned i = 0; i < capacity; ++i)
        if (old[i].key && old[i].seen != ui->frame) release(&old[i]);
    free(old);
}

void vv_state_free(Vivid *ui) {
    for (unsigned i = 0; i < ui->state_capacity; ++i)
        if (ui->states[i].key) release(&ui->states[i]);
    free(ui->states);
    ui->states = NULL;
    ui->state_count = ui->state_capacity = 0;
}
