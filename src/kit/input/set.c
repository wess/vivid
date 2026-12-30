#include "input.h"

static int order(const void *a, const void *b) {
    const int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return (x > y) - (x < y);
}

VividChoices vv_set(Vivid *ui, const int64_t *items, size_t count, size_t limit) {
    if (!items || !count || count > SIZE_MAX / 2 / sizeof(*items)) return (VividChoices){0};
    int64_t *all = vivid_copy(ui, items, count * sizeof(*items));
    if (!all) return (VividChoices){0};
    bool sorted = true;
    for (size_t i = 1; i < count; ++i) sorted &= all[i - 1] < all[i];
    if (!sorted) qsort(all, count, sizeof(*all), order);
    size_t n = 0;
    for (size_t i = 0; i < count; ++i)
        if (all[i] >= 0 && (uint64_t)all[i] < limit && (!n || all[n - 1] != all[i])) all[n++] = all[i];
    return (VividChoices){all, n};
}

static size_t place(const VividChoices *set, int64_t item) {
    size_t low = 0, high = set->count;
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        if (set->items[middle] < item) low = middle + 1; else high = middle;
    }
    return low;
}

bool vv_set_has(const VividChoices *set, int64_t item) {
    const size_t at = place(set, item);
    return at < set->count && set->items[at] == item;
}

VividChoices vv_set_put(Vivid *ui, VividChoices set, int64_t item, bool in) {
    if (vv_set_has(&set, item) == in) return set;
    const size_t at = place(&set, item), after = set.count - at - !in;
    int64_t *items = vv_alloc(&ui->arena, (set.count + 1) * sizeof(*items));
    if (!items) return set;
    if (at) memcpy(items, set.items, at * sizeof(*items));
    if (in) items[at] = item;
    if (after) memcpy(items + at + in, set.items + at + !in, after * sizeof(*items));
    return (VividChoices){items, at + in + after};
}
