#ifndef VV_KIT_SLIDER_H
#define VV_KIT_SLIDER_H

#include "choice.h"
#include "figure.h"

typedef struct {
    double min, max, step, gap;
    double low, high;
    bool pair;
    float thumb, bar, letters;
    const VividSliderMark *marks;
    size_t mark_count;
    const char *font;
    VividColor accent, rail, knob, ink;
    int ringed;
} VvTrack;

void vv_slider_settle(VvTrack *track);
double vv_slider_snap(const VvTrack *track, double raw);
double vv_slider_step(const VvTrack *track, double from, int count);
void vv_slider_move(VvTrack *track, bool high, double raw);
float vv_slider_x(const VvTrack *track, VividRect bounds, double value);
double vv_slider_value(const VvTrack *track, VividRect bounds, float x);
void vv_slider_paint(Vivid *ui, VividRect bounds, void *track);

typedef struct { VvWire wire; VvTrack track; } VvSlider;
VividKey vv_slider_end(const VvSlider *slide, bool high);
bool vv_slider_high(Vivid *ui, const VvSlider *slide);
bool vv_slider_event(Vivid *ui, const VividEvent *event, void *slide);

typedef struct {
    const char *label, *note, *prefix, *suffix, *display;
    bool no_value, disabled;
    VividColor color;
    VividScale size;
} VvSliderLook;

#endif
