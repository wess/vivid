#ifndef VV_KIT_TOAST_H
#define VV_KIT_TOAST_H

#include "../note.h"

typedef struct VvToast {
    struct VvToast *next;
    VividToast toast;
    char *words;
    uint64_t id;
    float left;
    bool started, closed;
} VvToast;
typedef struct {
    VvToast *first;
    uint64_t last;
    double time;
    bool paused;
} VvToasts;
VvToasts *vv_toasts(Vivid *ui);
/* Only the view may do it, because handlers still use them. */
void vv_toasts_sweep(VvToasts *toasts);
bool vv_toast_shut(Vivid *ui, uint64_t id);

#endif
