#ifndef VV_KIT_PANE_H
#define VV_KIT_PANE_H

#include "../data/tabs/tabs.h"
#include <vivid/kit/pane.h>

typedef struct {
    VividKey key;
    const char *label;
    bool vertical, disabled;
    float size, at;
    VividHandler handler;
    void *context;
} VvDivider;
VividId vv_divider(Vivid *ui, VividId parent, VvDivider divider);
float vv_split_ratio(float position, float extent, float handle, float min_first, float min_second);

/* Cells refer to each other by place in the array plus one, so zero is none. */
enum { VV_SPLIT_DEPTH = 32 };
typedef struct {
    VividPane name;
    uint32_t up, first, second;
    bool split, vertical;
    float ratio;
    uint64_t *items;
    size_t count, capacity, active;
} VvCell;
struct VividPanes {
    VvCell *cells;
    size_t count, capacity, unused;
    uint32_t root;
    VividPane names, focused;
    bool zoomed;
};
static inline VvCell *vv_cell_of(const VividPanes *p, uint32_t id) { return &p->cells[id - 1]; }
uint32_t vv_cell_named(const VividPanes *panes, VividPane name);
uint32_t vv_cell_add(VividPanes *panes);
void vv_cell_drop(VividPanes *panes, uint32_t id);
unsigned vv_cell_depth(const VividPanes *panes, uint32_t id);
void vv_cell_swap(VividPanes *panes, uint32_t from, uint32_t to);
void vv_cell_split(VividPanes *panes, uint32_t at, uint32_t made, uint32_t split, VividPaneSide side);
void vv_cells_free(VividPanes *panes);
VividRect vv_cell_area(const VividPanes *panes, uint32_t id, VividRect within, float line);

static inline bool vv_is_edge(VividPaneSide side) {
    return side == VV_PANE_LEFT || side == VV_PANE_RIGHT || side == VV_PANE_UP || side == VV_PANE_DOWN;
}

uint32_t vv_pane_cell(const VividPanes *panes, VividPane pane);
uint32_t vv_pane_first(const VividPanes *panes, uint32_t id);
uint32_t vv_pane_next(const VividPanes *panes, uint32_t id);
uint32_t vv_pane_beside(const VividPanes *panes, uint32_t id, VividPaneSide side);
uint32_t vv_pane_holding(const VividPanes *panes, uint64_t item);
size_t vv_pane_index(const VvCell *pane, uint64_t item);
bool vv_pane_insert(VvCell *pane, uint64_t item, size_t index);
void vv_pane_take(VividPanes *panes, uint32_t id, uint64_t item);
bool vv_items_repeat(const VividPanes *panes);
static inline float vv_split_clamp(float ratio) { return vv_clamp(ratio, 0.1f, 0.9f); }

typedef struct {
    VvWire wire;
    VividPanes *panes;
    const char *kind;
    VividKey tabs;
    bool tears;
} VvGroup;
typedef struct {
    const VvGroup *group;
    VvTabs strip;
    const uint64_t *items;
    VividPane name;
} VvPane;
bool vv_pane_strip_event(Vivid *ui, const VividEvent *event, void *pane);
bool vv_pane_tab_event(Vivid *ui, const VividEvent *event, void *pane);
bool vv_pane_bar_event(Vivid *ui, const VividEvent *event, void *pane);
bool vv_pane_body_event(Vivid *ui, const VividEvent *event, void *pane);
bool vv_pane_event(Vivid *ui, const VividEvent *event, void *pane);
void vv_group_send(Vivid *ui, const VvGroup *group, VividEventKind kind, uint64_t index, VividEvent rest);
bool vv_group_dragged(const VvGroup *group, VividKey source, uint64_t *item);

VividPaneSide vv_drop_side(VividRect pane, VividPoint at);
void vv_drop_overlay(Vivid *ui, VividId parent, VividPaneSide side);

typedef struct { bool top, left, right; } VvEdges;
void vv_pane_bar(Vivid *ui, VividId parent, const VividPaneGroup *group, const VvPane *pane,
                 const VividTab *tabs, VvEdges edges);

#endif
