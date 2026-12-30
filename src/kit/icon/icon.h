#ifndef VV_KIT_ICON_H
#define VV_KIT_ICON_H

#include "../kit.h"

typedef struct { const char *name; uint32_t code; } VvIconName;
extern const VvIconName vv_icon_names[];
extern const unsigned vv_icon_count;
extern const uint64_t vv_lucide[];
extern const size_t vv_lucide_bytes;

#endif
