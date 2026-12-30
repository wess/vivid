#ifndef VV_KIT_STRIP_H
#define VV_KIT_STRIP_H

#include "items.h"

typedef struct {
    VvWire wire;
    const VividMenuItem *items;
    size_t count;
    VividScale size;
    float height, pad, text, gap;
    unsigned active;
    bool chevrons, letters;
} VvStrip;
VividId vv_strip(Vivid *ui, VividId parent, VividNode box, VvStrip strip);
int64_t vv_strip_letter(const VividMenuItem *item, uint64_t *used);

typedef struct {
    VividKey key, back;
    size_t count;
    char letters[64];
    unsigned modifiers, inputs;
    bool held, shown;
} VvAccess;
VividKey vv_strip_key(VividKey key, size_t i);
void vv_strip_open(Vivid *ui, VividKey key, size_t i, bool menu);

#endif
