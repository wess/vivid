#include "../pane.h"

size_t vv_pane_index(const VvCell *c, uint64_t item) {
    for (size_t i = 0; i < c->count; ++i) if (c->items[i] == item) return i;
    return SIZE_MAX;
}

bool vv_pane_insert(VvCell *c, uint64_t item, size_t index) {
    if (!vv_grow((void **)&c->items, &c->capacity, c->count, sizeof(*c->items))) return false;
    if (index > c->count) index = c->count;
    memmove(c->items + index + 1, c->items + index, (c->count - index) * sizeof(*c->items));
    c->items[index] = item;
    c->active = index;
    c->count++;
    return true;
}

uint32_t vv_pane_holding(const VividPanes *p, uint64_t item) {
    for (size_t i = 0; i < p->count; ++i)
        if (vv_pane_index(&p->cells[i], item) != SIZE_MAX) return (uint32_t)i + 1;
    return 0;
}

static uint32_t before(const VividPanes *p, uint32_t id) {
    uint32_t last = 0;
    for (uint32_t at = vv_pane_first(p, p->root); at && at != id; at = vv_pane_next(p, at)) last = at;
    return last;
}

void vv_pane_take(VividPanes *p, uint32_t id, uint64_t item) {
    VvCell *c = vv_cell_of(p, id);
    const size_t at = vv_pane_index(c, item);
    if (at == SIZE_MAX) return;
    c->count--;
    memmove(c->items + at, c->items + at + 1, (c->count - at) * sizeof(*c->items));
    if (at < c->active || (c->active && c->active == c->count)) c->active--;
    if (c->count || !c->up) return;
    if (p->focused == c->name) {
        const uint32_t last = before(p, id);
        p->focused = vv_cell_of(p, last ? last : vv_pane_next(p, id))->name;
    }
    const uint32_t up = c->up;
    const VvCell *split = vv_cell_of(p, up);
    vv_cell_swap(p, up, split->first == id ? split->second : split->first);
    vv_cell_drop(p, id);
    vv_cell_drop(p, up);
}

static int order(const void *a, const void *b) {
    const uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b;
    return (x > y) - (x < y);
}

bool vv_items_repeat(const VividPanes *p) {
    size_t count = 0;
    for (size_t i = 0; i < p->count; ++i) count += p->cells[i].count;
    if (count < 2) return false;
    uint64_t *all = calloc(count, sizeof(*all));
    if (!all) return true;
    size_t at = 0;
    for (size_t i = 0; i < p->count; ++i) {
        const VvCell *c = &p->cells[i];
        if (c->count) memcpy(all + at, c->items, c->count * sizeof(*all));
        at += c->count;
    }
    qsort(all, count, sizeof(*all), order);
    bool repeat = false;
    for (size_t i = 1; i < count && !repeat; ++i) repeat = all[i] == all[i - 1];
    free(all);
    return repeat;
}
