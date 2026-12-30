#ifndef VV_KIT_CHOICE_H
#define VV_KIT_CHOICE_H

#include "../kit.h"
#include <vivid/kit/choice.h>

bool vv_choice_flip(Vivid *ui, const VividEvent *event, void *context);

typedef struct {
    const char *label, *note;
    bool checked, mixed, round;
    VividColor color;
    VividScale size;
} VvMark;
VividId vv_choice_mark(Vivid *ui, VividId parent, VividNode box, VvMark mark);

typedef struct {
    VvWire wire;
    const VividOption *options;
    size_t count;
    int64_t selected;
    const bool *checked;
    bool multiple, clearable;
    int64_t stop;
} VvGroup;
VvGroup *vv_choice_group(Vivid *ui, VvGroup made);
bool vv_choice_on(const VvGroup *group, size_t i);
VividNode vv_choice_node(const VvGroup *group, size_t i, VividRole role);
VividKey vv_choice_key(const VvGroup *group, size_t i);

#endif
