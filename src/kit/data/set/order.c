#include "../data.h"

static bool room(VvOrder *o, size_t count) {
    if (count <= o->capacity) return true;
    if (count > SIZE_MAX / sizeof(size_t)) return false;
    size_t *items = realloc(o->items, count * sizeof(*items));
    if (items) o->items = items;
    size_t *spare = realloc(o->spare, count * sizeof(*spare));
    if (spare) o->spare = spare;
    if (!items || !spare) return false;
    o->capacity = count;
    return true;
}

static bool before(const VvOrderBy *by, size_t a, size_t b) {
    const int way = by->compare(by->how, a, b);
    return way < 0 || (way == 0 && a < b);
}

static bool sorted(const VvOrder *o, const VvOrderBy *by) {
    for (size_t i = 1; i < o->count; ++i) if (!before(by, o->items[i - 1], o->items[i])) return false;
    return true;
}

/* The library's sort isn't stable and passes no context. */
static void merge(VvOrder *o, const VvOrderBy *by) {
    for (size_t width = 1; width < o->count; width = width > o->count / 2 ? o->count : width * 2) {
        for (size_t low = 0; low < o->count;) {
            const size_t middle = width < o->count - low ? low + width : o->count;
            const size_t high = width < o->count - middle ? middle + width : o->count;
            size_t a = low, b = middle;
            for (size_t i = low; i < high; ++i)
                o->spare[i] = b >= high ||
                    (a < middle && before(by, o->items[a], o->items[b])) ? o->items[a++] : o->items[b++];
            low = high;
        }
        size_t *done = o->spare;
        o->spare = o->items;
        o->items = done;
    }
}

static bool list(VvOrder *o, const VvOrderBy *by, bool sort) {
    size_t kept = 0;
    uint64_t sum = 0;
    for (size_t i = 0; i < by->count; ++i) {
        if (by->keep && !by->keep(by->how, i)) continue;
        o->spare[kept++] = i;
        sum += vv_mix(i + 1);
    }
    if (sort && o->listed && o->count == kept && o->sum == sum) return true;
    size_t *made = o->spare;
    o->spare = o->items;
    o->items = made;
    o->count = kept;
    o->sum = sum;
    return false;
}

void vv_order(VvOrder *o, VvOrderBy by) {
    const bool sort = by.sort && by.compare;
    if ((!sort && !by.keep) || !room(o, by.count)) {
        o->listed = false;
        o->count = o->source = by.count;
        o->sort = 0;
        o->begun = true;
        return;
    }
    const bool same = o->begun && o->listed && o->source == by.count && o->sort == (sort ? by.sort : 0);
    if (same && by.revision && o->revision == by.revision) return;
    const bool kept = list(o, &by, sort);
    if (sort && !(same && kept && sorted(o, &by))) merge(o, &by);
    o->listed = o->begun = true;
    o->source = by.count;
    o->sort = sort ? by.sort : 0;
    o->revision = by.revision;
}

void vv_order_free(VvOrder *o) {
    free(o->items);
    free(o->spare);
    *o = (VvOrder){0};
}

size_t vv_order_find(const VvOrder *o, size_t row) {
    if (!o->listed) return row < o->count ? row : SIZE_MAX;
    for (size_t i = 0; i < o->count; ++i) if (o->items[i] == row) return i;
    return SIZE_MAX;
}
