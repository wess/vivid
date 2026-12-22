#ifndef KITCHEN_PALETTE_H
#define KITCHEN_PALETTE_H
#include "model.h"

#define BG VV_COLOR(0x151d1f)
#define TOP_BG VV_COLOR(0x192326)
#define SURFACE VV_COLOR(0x1d292c)
#define PANEL VV_COLOR(0x202e30)
#define FIELD VV_COLOR(0x152124)
#define LINE VV_COLOR(0x334548)
#define LIGHT VV_COLOR(0xf4f0e2)
#define MUTED VV_COLOR(0xa8b9b7)
#define SAGE VV_COLOR(0x9edfc7)
#define PEACH VV_COLOR(0xffc897)

#define LABEL(ui, parent, label, size, color, ...) \
    VV_TEXT(ui, parent, label, .font_size = (size), .ink = (color), __VA_ARGS__)
#define CARD(ui, parent, ...) \
    VV_NODE(ui, parent, .width = VV_FILL, .padding = 16, .gap = 11, .radius = 12, \
            .border = 1, .fill = PANEL, .outline = LINE, __VA_ARGS__)
void kitchen_hero(Vivid *ui, VividId parent, const Kitchen *model);
void kitchen_controls(Vivid *ui, VividId parent, const Kitchen *model, bool wide);
void kitchen_details(Vivid *ui, VividId parent, const Kitchen *model);
#endif
