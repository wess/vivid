#include "../data.h"

static size_t place(const VividKeys *set, VividKey key) {
    size_t low = 0, high = set->count;
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        if (set->keys[middle] < key) low = middle + 1;
        else high = middle;
    }
    return low;
}

bool vivid_keys_has(const VividKeys *set, VividKey key) {
    if (!set || !set->count) return false;
    const size_t at = place(set, key);
    return at < set->count && set->keys[at] == key;
}

bool vivid_keys_set(VividKeys *set, VividKey key, bool on) {
    if (!set) return false;
    const size_t at = place(set, key);
    const bool has = at < set->count && set->keys[at] == key;
    if (has == on) return true;
    if (!on) {
        memmove(set->keys + at, set->keys + at + 1, (set->count - at - 1) * sizeof(*set->keys));
        set->count--;
        return true;
    }
    if (!vv_grow((void **)&set->keys, &set->capacity, set->count, sizeof(*set->keys))) return false;
    memmove(set->keys + at + 1, set->keys + at, (set->count - at) * sizeof(*set->keys));
    set->keys[at] = key;
    set->count++;
    return true;
}

void vivid_keys_free(VividKeys *set) {
    if (!set) return;
    free(set->keys);
    *set = (VividKeys){0};
}

void vivid_reorder(void *items, size_t count, size_t size, size_t from, size_t to) {
    if (!items || !size || from == to || from >= count || to >= count) return;
    unsigned char *bytes = items, held[256];
    for (size_t done = 0; done < size; done += sizeof(held)) {
        const size_t part = size - done < sizeof(held) ? size - done : sizeof(held);
        memcpy(held, bytes + from * size + done, part);
        for (size_t i = from; i != to; i = to > from ? i + 1 : i - 1)
            memcpy(bytes + i * size + done, bytes + (to > from ? i + 1 : i - 1) * size + done, part);
        memcpy(bytes + to * size + done, held, part);
    }
}
