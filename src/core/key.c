#include "../internal.h"

uint64_t vv_hash(uint64_t seed, const void *data, size_t bytes) {
    const uint8_t *p = data;
    uint64_t h = seed ^ (bytes * UINT64_C(0x9e3779b97f4a7c15));
    for (; bytes >= 8; bytes -= 8, p += 8) {
        uint64_t word;
        memcpy(&word, p, 8);
        h = (h ^ word) * UINT64_C(0xff51afd7ed558ccd);
        h ^= h >> 32;
    }
    uint64_t tail = 0;
    for (size_t i = 0; i < bytes; ++i) tail |= (uint64_t)p[i] << (i * 8);
    return vv_mix(h ^ tail);
}

VividKey vivid_key(const char *name) {
    if (!name || !*name) return 0;
    uint64_t key = UINT64_C(14695981039346656037);
    for (; *name; ++name) key = (key ^ (unsigned char)*name) * UINT64_C(1099511628211);
    return key ? key : 1;
}

VividKey vivid_subkey(VividKey key, const char *part) {
    const uint64_t mixed = vv_mix(key ^ (vivid_key(part) * UINT64_C(0x9e3779b97f4a7c15)));
    return mixed ? mixed : 1;
}

VividKey vivid_indexkey(VividKey key, uint64_t index) {
    const uint64_t mixed = vv_mix(key + (index + 1) * UINT64_C(0x9e3779b97f4a7c15));
    return mixed ? mixed : 1;
}

VvPlace *vv_place(const VvPlaces *places, VividKey key) {
    if (!key || !places->count) return NULL;
    const unsigned mask = places->capacity - 1;
    for (unsigned i = (unsigned)vv_mix(key) & mask; places->items[i].key; i = (i + 1) & mask)
        if (places->items[i].key == key) return &places->items[i];
    return NULL;
}

static bool types(const VividNode *d) { return d->role == VV_TEXTBOX || d->editor || d->input; }

void vv_places_build(Vivid *ui) {
    unsigned keyed = 0, capacity = 64;
    for (VividId id = 1; id <= ui->count; ++id) keyed += ui->nodes[id].key != 0;
    while (capacity < keyed * 2) capacity *= 2;
    VvPlaces *p = &ui->places;
    ui->scopes.count = ui->scopes.bytes = 0;
    if (capacity > p->capacity || capacity * 8 < p->capacity) {
        VvPlace *items = malloc(capacity * sizeof(*items));
        if (!items) { p->count = 0; ui->overflow = true; return; }
        free(p->items);
        p->items = items;
        p->capacity = capacity;
    }
    memset(p->items, 0, p->capacity * sizeof(*p->items));
    p->count = keyed;
    const unsigned mask = p->capacity - 1;
    for (VividId id = 1; id <= ui->count; ++id) {
        const VvNode *n = &ui->nodes[id];
        if (n->desc.scope && n->scope == ui->scopes.count + 1) vv_scope_keep(ui, n);
        if (!n->key) continue;
        unsigned i = (unsigned)vv_mix(n->key) & mask;
        while (p->items[i].key && p->items[i].key != n->key) i = (i + 1) & mask;
        if (!p->items[i].key)
            p->items[i] = (VvPlace){n->key, id, n->rect, n->clip, n->scroll_x, n->scroll_y,
                                    n->limit_x, n->limit_y, n->scope, types(&n->desc)};
    }
    ui->scopes.page = vv_scope_page(ui);
}

VividId vv_lookup(const Vivid *ui, VividKey key) {
    const VvPlace *place = vv_place(&ui->places, key);
    return place && place->id <= ui->count ? place->id : 0;
}
