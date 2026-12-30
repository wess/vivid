#ifndef VV_KIT_COMBO_H
#define VV_KIT_COMBO_H

#include "../input.h"

typedef struct { VvList list; int64_t chip; } VvCombo;
typedef struct {
    VvWire wire;
    VividEditor *editor;
    VvPicks picks;
    VividChoices chosen;
    const char **names;
    size_t chips;
    int64_t selected;
    bool multiple, create, clearable;
} VvComboBox;

VvCombo *vv_combo(Vivid *ui, VividKey key);
void vv_combo_match(Vivid *ui, VvComboBox *box, VvCombo *state, bool restart);

bool vv_combo_keys(Vivid *ui, const VividEvent *event, void *context);
bool vv_combo_press(Vivid *ui, const VividEvent *event, void *context);
bool vv_combo_panel(Vivid *ui, const VividEvent *event, void *context);
bool vv_combo_pick(Vivid *ui, const VividEvent *event, void *context);
bool vv_combo_drop(Vivid *ui, const VividEvent *event, void *context);
bool vv_combo_clear(Vivid *ui, const VividEvent *event, void *context);
bool vv_combo_toggle(Vivid *ui, const VividEvent *event, void *context);

#endif
