#ifndef VV_KIT_TABS_H
#define VV_KIT_TABS_H

#include "../data.h"

typedef struct {
    VvWire wire;
    VividKey *tabs;
    VividTab *items;
    size_t count;
    int64_t active;
    const char *kind;
    bool vertical, manual, closes;
} VvTabs;
VvTabs *vv_tabs_copy(Vivid *ui, VvWire wire, const VividTab *tabs, size_t count, int64_t active);
size_t vv_tabs_stop(const Vivid *ui, const VvTabs *tabs);
void vv_tabs_send(Vivid *ui, const VvTabs *tabs, VividEventKind kind, size_t tab, float value);
typedef struct { bool crowded; } VvStrip;
VvStrip vv_tabs_strip(Vivid *ui, const VvTabs *tabs, VividNode *node);
VividId vv_tabs_button(Vivid *ui, VividId parent, VividKey key, const char *icon, const char *label,
                       float side, VividNode node);
typedef struct {
    size_t at;
    float size;
    VividColor line, ink;
    VividHandler handler;
    const void *context;
    void *drag_data;
    bool stop, disabled, dragged;
} VvTabLook;
void vv_tabs_tab(Vivid *ui, VividId parent, const VvTabs *strip, const VividTab *tab, VvTabLook look);
void vv_tabs_more(Vivid *ui, VividId parent, const VvTabs *strip, const VividTab *tabs,
                  VividScale size, float side);
bool vv_tabs_event(Vivid *ui, const VividEvent *event, void *context);

#endif
