#ifndef VV_KIT_NOTE_H
#define VV_KIT_NOTE_H

#include "../kit.h"
#include <vivid/kit/feedback.h>

typedef struct {
    const char *title, *message, *icon;
    VividColor accent, ink, text, dimmed;
    const VvWire *shut;
} VvNote;
VividId vv_note(Vivid *ui, VividId row, VvNote note);
VividNode vv_note_card(const VividTheme *theme);
void vv_note_bar(Vivid *ui, VividId card, VividColor accent);

#endif
