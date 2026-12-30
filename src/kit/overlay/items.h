#ifndef VV_KIT_ITEMS_H
#define VV_KIT_ITEMS_H

#include "../kit.h"
#include <vivid/kit/overlay.h>

enum { VV_MENU_DEPTH = 8 };
typedef struct {
    bool open;
    unsigned depth;
    unsigned turn;
    int64_t at[VV_MENU_DEPTH];
    VvList typing;
    VividPoint point;
    uint64_t frame;
    const VividMenuItem *next;
} VvMenuState;

VvMenuState *vv_menu_state(Vivid *ui, VividKey key);
void vv_menu_open(VvMenuState *state);
void vv_menu_first(VvMenuState *state, const VividMenuItem *items, size_t count);
typedef struct {
    VvWire wire;
    const VividMenuItem *items;
    size_t count;
    VividScale size;
    VividKey anchor_to;
    VividAnchor anchor;
    float gap;
    bool match_width;
    VividHandler keys;
    void *context;
    float width;
} VvMenuPanel;
const char *vv_menu_label(const VividMenuItem *item);
const char *vv_menu_shortcut(Vivid *ui, const VividMenuItem *item);
bool vv_menu_heading(const VividMenuItem *item);
void vv_menu_system(Vivid *ui, VividSystemItem item);
void vv_menu_run(Vivid *ui, const VvWire *wire, const VividMenuItem *item);
const char *vv_strokes(Vivid *ui, const char *text);
void vv_menu_panels(Vivid *ui, VividId parent, VvMenuState *state, VvMenuPanel panel);

#endif
