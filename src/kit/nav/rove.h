#ifndef VV_KIT_ROVE_H
#define VV_KIT_ROVE_H

#include "../kit.h"

typedef struct { VividKey *keys; size_t count; } VvRove;
VvRove vv_rove(Vivid *ui, size_t count);
size_t vv_rove_stop(const Vivid *ui, const VvRove *rove, size_t usual);
bool vv_rove_key(Vivid *ui, const VvRove *rove, const VividEvent *event);

#endif
