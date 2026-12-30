#ifndef VV_KIT_COLOR_H
#define VV_KIT_COLOR_H

#include "../input.h"

/* Each from zero to one. A gray has no hue of its own, so the last one stays. */
typedef struct { float h, s, v, a; } VvHsv;
VvHsv vv_hsv(VividColor color, VvHsv before);
VividColor vv_hsv_color(VvHsv shade);
bool vv_color_same(VividColor a, VividColor b);

typedef struct { VvHsv shade; VividColor seen; bool open, begun; int64_t at; } VvPalette;
VvPalette *vv_color_state(Vivid *ui, VividKey key);

typedef struct {
    VvWire wire;
    VividEditor *editor;
    VividColor value;
    const VividColor *swatches;
    size_t count;
    unsigned columns;
    bool alpha, readonly, plain;
} VvColorBox;
void vv_color_pick(Vivid *ui, VvColorBox *box, VividColor color);
void vv_color_open(Vivid *ui, VvColorBox *box, bool open);

void vv_color_popup(Vivid *ui, VividId parent, VvColorBox *box);
void vv_color_sliders(Vivid *ui, VividId parent, VvColorBox *box);
void vv_color_swatches(Vivid *ui, VividId parent, VvColorBox *box);
void vv_color_checks(Vivid *ui, VividRect rect, float side);
enum { VV_COLOR_WIDTH = 222 };

#endif
