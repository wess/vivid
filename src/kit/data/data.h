#ifndef VV_KIT_DATA_H
#define VV_KIT_DATA_H

#include "../kit.h"
#include <vivid/kit/data.h>

bool vv_grow(void **items, size_t *capacity, size_t count, size_t size);
bool vv_rows_assign(VividRows *rows, size_t *items, size_t count);

typedef struct {
    size_t *items, *spare;
    size_t count, capacity, source;
    uint64_t sum;
    int sort;
    unsigned revision;
    bool begun, listed;
} VvOrder;
typedef struct {
    size_t count;
    int sort;
    unsigned revision;
    bool (*keep)(const void *how, size_t row);
    int (*compare)(const void *how, size_t a, size_t b);
    const void *how;
} VvOrderBy;
void vv_order(VvOrder *order, VvOrderBy by);
void vv_order_free(VvOrder *order);

static inline size_t vv_order_at(const VvOrder *o, size_t shown) {
    return o->listed ? o->items[shown] : shown;
}

size_t vv_order_find(const VvOrder *order, size_t row);

/* Heights include the gap below a row. Rows that were not measured count as the average. */
typedef struct { double sum; uint32_t known; } VvBlock;
typedef struct {
    size_t count, known, blocks_count;
    double sum;
    float height;
    bool varied;
    float *rows;
    VvBlock *blocks;
} VvRuler;
void vv_ruler_resize(VvRuler *ruler, size_t count, bool varied, int64_t shift);
void vv_ruler_set(VvRuler *ruler, size_t row, float height);
double vv_ruler_top(const VvRuler *ruler, size_t row);
float vv_ruler_height(const VvRuler *ruler, size_t row);
size_t vv_ruler_find(const VvRuler *ruler, double y, double *into);
void vv_ruler_free(VvRuler *ruler);

typedef struct {
    VvRuler ruler;
    size_t at;
    double into;
    size_t mark, hold;
    VividKey mark_key, hold_key;
    struct { size_t row; VividShow how; bool live, data; } goal;
    bool begun, tail, bottom, held, tells;
    float view, width, pad, gap;
    VividSize real;
    float want;
    double offset, limit;
    size_t first, shown;
    float grab;
} VvRollState;
typedef struct {
    VvWire wire;
    VividKey view;
    size_t count;
    VividRowBuild row;
    uint64_t (*identify)(size_t index, void *data);
    void *data;
    float height, guess, gap, pad, overscan;
    float inset;
    bool varied, follow, bottom, no_bar;
    bool tells;
    VividRole role;
} VvRoll;
VvRollState *vv_roll_state(Vivid *ui, VividKey owner);
VividId vv_roll(Vivid *ui, VividId parent, VividNode node, VvRoll roll);
void vv_roll_show(Vivid *ui, VividKey owner, size_t row, VividShow how);
bool vv_roll_to(Vivid *ui, const VvWire *wire, VvRollState *state, double offset);
bool vv_roll_event(Vivid *ui, const VividEvent *event, void *context);
void vv_roll_bar(Vivid *ui, VividId view, const VvRoll *roll, const VvRollState *state);

void vv_nothing(Vivid *ui, VividId parent, const char *text);

size_t vv_drag_slot(const Vivid *ui, const VividKey *rows, size_t count, VividPoint at, bool across);
void vv_drag_mark(Vivid *ui, VividId parent, VividKey box, const VividKey *rows, size_t count, size_t slot,
                  bool across, float gap);
void vv_drag_chip(Vivid *ui, VividId parent, const char *label);
void vv_drag_scroll(Vivid *ui, VividId id, bool across);

#endif
