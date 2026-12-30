#ifndef VV_KIT_PART_H
#define VV_KIT_PART_H

#include "../kit.h"
#include <vivid/kit/feedback.h>

typedef struct { float share; VividColor color; const char *label; } VvPart;
VvPart *vv_parts(Vivid *ui, const VividProgressPart *parts, size_t *count, float value, VividColor color);

#endif
