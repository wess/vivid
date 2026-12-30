#include "../data.h"

bool vv_grow(void **items, size_t *capacity, size_t count, size_t size) {
    if (count < *capacity) return true;
    const size_t next = *capacity ? *capacity * 2 : 8;
    if (next < *capacity || next > SIZE_MAX / size) return false;
    void *grown = realloc(*items, next * size);
    if (!grown) return false;
    *items = grown;
    *capacity = next;
    return true;
}

static size_t range_at(const VividRows *rows, size_t row) {
    size_t low = 0, high = rows->count;
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        if (rows->ranges[middle].end > row) high = middle;
        else low = middle + 1;
    }
    return low;
}

bool vivid_rows_has(const VividRows *rows, size_t row) {
    if (!rows || !rows->count) return false;
    const size_t at = range_at(rows, row);
    return at < rows->count && rows->ranges[at].first <= row;
}

static bool insert(VividRows *rows, size_t at, VividRowRange range) {
    if (!vv_grow((void **)&rows->ranges, &rows->capacity, rows->count, sizeof(*rows->ranges))) return false;
    memmove(rows->ranges + at + 1, rows->ranges + at, (rows->count - at) * sizeof(*rows->ranges));
    rows->ranges[at] = range;
    rows->count++;
    return true;
}

static void erase(VividRows *rows, size_t at, size_t count) {
    if (!count) return;
    memmove(rows->ranges + at, rows->ranges + at + count, (rows->count - at - count) * sizeof(*rows->ranges));
    rows->count -= count;
}

static bool add(VividRows *rows, size_t first, size_t end) {
    const size_t at = first ? range_at(rows, first - 1) : 0;
    size_t last = at;
    while (last < rows->count && rows->ranges[last].first <= end) {
        if (rows->ranges[last].first < first) first = rows->ranges[last].first;
        if (rows->ranges[last].end > end) end = rows->ranges[last].end;
        last++;
    }
    if (last == at) return insert(rows, at, (VividRowRange){first, end});
    rows->ranges[at] = (VividRowRange){first, end};
    erase(rows, at + 1, last - at - 1);
    return true;
}

static bool cut(VividRows *rows, size_t first, size_t end) {
    size_t at = range_at(rows, first);
    if (at < rows->count && rows->ranges[at].first < first) {
        VividRowRange *r = &rows->ranges[at];
        if (r->end > end) {
            const VividRowRange tail = {end, r->end};
            if (!insert(rows, at + 1, tail)) return false;
            rows->ranges[at].end = first;
            return true;
        }
        r->end = first;
        at++;
    }
    size_t last = at;
    while (last < rows->count && rows->ranges[last].end <= end) last++;
    erase(rows, at, last - at);
    if (at < rows->count && rows->ranges[at].first < end) rows->ranges[at].first = end;
    return true;
}

bool vivid_rows_set(VividRows *rows, size_t first, size_t end, bool on) {
    if (!rows) return false;
    if (first >= end) return true;
    return on ? add(rows, first, end) : cut(rows, first, end);
}

size_t vivid_rows_count(const VividRows *rows) {
    size_t count = 0;
    for (size_t i = 0; rows && i < rows->count; ++i) count += rows->ranges[i].end - rows->ranges[i].first;
    return count;
}

bool vivid_rows_next(const VividRows *rows, size_t from, size_t *row) {
    if (!rows) return false;
    const size_t at = range_at(rows, from);
    if (at >= rows->count) return false;
    if (row) *row = rows->ranges[at].first > from ? rows->ranges[at].first : from;
    return true;
}

void vivid_rows_free(VividRows *rows) {
    if (!rows) return;
    free(rows->ranges);
    *rows = (VividRows){0};
}

static int by_number(const void *a, const void *b) {
    const size_t x = *(const size_t *)a, y = *(const size_t *)b;
    return x < y ? -1 : x > y;
}

bool vv_rows_assign(VividRows *rows, size_t *items, size_t count) {
    qsort(items, count, sizeof(*items), by_number);
    rows->count = 0;
    for (size_t i = 0; i < count; ++i) {
        VividRowRange *last = rows->count ? &rows->ranges[rows->count - 1] : NULL;
        if (last && items[i] <= last->end) { if (items[i] == last->end) last->end++; continue; }
        if (!insert(rows, rows->count, (VividRowRange){items[i], items[i] + 1})) return false;
    }
    return true;
}
