#ifndef VV_KIT_TREE_H
#define VV_KIT_TREE_H

#include "../data.h"

enum { VV_TREE_DEPTH = 256, VV_TREE_ROWS = 1 << 22 };

typedef struct {
    VividKey id, from;
    size_t index, up;
    size_t label;
    uint16_t depth;
    bool branch, open, disabled;
} VvTreeRow;
typedef struct {
    VvTreeRow *rows;
    size_t count, capacity;
    char *text;
    size_t bytes, room;
    VividKeys own;
    uint64_t opened;
    unsigned revision;
    bool read;
    VvList typing;
} VvTreeState;
VvTreeState *vv_tree_state(Vivid *ui, VividKey key);
void vv_tree_read(Vivid *ui, VvTreeState *state, const VividTreeView *tree, const VividKeys *open);
size_t vv_tree_find(const VvTreeState *state, VividKey node);

typedef struct {
    VvWire wire;
    VividKeys *open;
    VividKey selected;
    bool expanded, scrolls;
} VvTree;

static inline bool vv_tree_open(const VvTree *t, VividKey node) {
    return vivid_keys_has(t->open, node) != t->expanded;
}

bool vv_tree_event(Vivid *ui, const VividEvent *event, void *context);
bool vv_tree_row(Vivid *ui, const VividEvent *event, void *context);
bool vv_tree_chevron(Vivid *ui, const VividEvent *event, void *context);

#endif
