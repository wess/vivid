#ifndef VV_KIT_DIALOG_H
#define VV_KIT_DIALOG_H

#include "../kit.h"
#include <vivid/kit/overlay.h>

typedef struct { VvWire wire; bool sticky; } VvShut;
VividNode vv_scrim(Vivid *ui, VividId parent, VvShut *shut, float shade);
/* Only the lowest dialog draws its shade. */
typedef struct { uint64_t frame, drawn; VividKey lowest; float most; bool tour; } VvShade;
VvShade *vv_shade(Vivid *ui);
void vv_scrim_leave(Vivid *ui, VividNode *scrim, bool open);
bool vv_shut_press(Vivid *ui, const VividEvent *event, void *shut);
typedef struct { const char *title; bool no_close; float pad; } VvHead;
VividId vv_dialog(Vivid *ui, VividId box, VvShut *shut, VvHead head);
typedef struct { VividId box, body; float pad; VvShut *shut; } VvModal;
bool vv_modal(Vivid *ui, VividId parent, VividModal p, VvModal *made);

#endif
