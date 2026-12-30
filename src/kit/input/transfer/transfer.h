#ifndef VV_KIT_TRANSFER_H
#define VV_KIT_TRANSFER_H

#include "../input.h"

typedef struct { bool *checked; size_t count; VvList lists[2]; } VvMarks;
VvMarks *vv_marks(Vivid *ui, VividKey key);

typedef struct VvTransfer VvTransfer;
typedef struct {
    VvTransfer *of;
    int side;
    VvPicks picks;
    size_t total, checked;
    const VvMarks *marks;
} VvSide;
struct VvTransfer {
    VvWire wire;
    VividChoices chosen;
    VvSide sides[2];
};
VividKey vv_side_key(const VvSide *side, const char *part);

bool vv_side_keys(Vivid *ui, const VividEvent *event, void *context);
bool vv_side_row(Vivid *ui, const VividEvent *event, void *context);
bool vv_side_all(Vivid *ui, const VividEvent *event, void *context);
bool vv_side_move(Vivid *ui, const VividEvent *event, void *context);

#endif
