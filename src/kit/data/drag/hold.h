#ifndef VV_KIT_HOLD_H
#define VV_KIT_HOLD_H

#include "../data.h"

typedef struct {
    VividKey source;
    char kind[64], label[64];
    void *payload;
} VvHold;
VvHold *vv_hold(Vivid *ui);

#endif
