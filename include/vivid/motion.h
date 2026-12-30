#ifndef VIVID_MOTION_H
#define VIVID_MOTION_H

#include <vivid/types.h>

typedef enum {
    VV_EASE_AUTO, /* The same as VV_EASE_OUT. */
    VV_EASE_LINEAR,
    VV_EASE_SPRING, /* Overshoots a little and settles. */
    VV_EASE_IN, VV_EASE_OUT, VV_EASE_IN_OUT,
    VV_EASE_IN_CUBIC, VV_EASE_OUT_CUBIC, VV_EASE_IN_OUT_CUBIC,
    VV_EASE_IN_QUART, VV_EASE_OUT_QUART, VV_EASE_IN_OUT_QUART,
    VV_EASE_IN_QUINT, VV_EASE_OUT_QUINT, VV_EASE_IN_OUT_QUINT,
    VV_EASE_IN_SINE, VV_EASE_OUT_SINE, VV_EASE_IN_OUT_SINE,
    VV_EASE_IN_EXPO, VV_EASE_OUT_EXPO, VV_EASE_IN_OUT_EXPO,
    VV_EASE_IN_CIRC, VV_EASE_OUT_CIRC, VV_EASE_IN_OUT_CIRC,
    VV_EASE_IN_BACK, VV_EASE_OUT_BACK, VV_EASE_IN_OUT_BACK,
    VV_EASE_IN_ELASTIC, VV_EASE_OUT_ELASTIC, VV_EASE_IN_OUT_ELASTIC,
    VV_EASE_IN_BOUNCE, VV_EASE_OUT_BOUNCE, VV_EASE_IN_OUT_BOUNCE,
    VV_EASES
} VividEase;

/* Goes before an ease where both can be given. A spring takes the time it needs, unless there is a
   duration. */
typedef enum { VV_CURVE_NONE, VV_CURVE_BEZIER, VV_CURVE_STEPS, VV_CURVE_SPRING } VividCurveKind;
typedef struct { VividCurveKind kind; float a, b, c, d; } VividCurve;
#define VV_BEZIER(x1, y1, x2, y2) ((VividCurve){VV_CURVE_BEZIER, (x1), (y1), (x2), (y2)})
#define VV_STEPS(count) ((VividCurve){VV_CURVE_STEPS, (float)(count), 0, 0, 0})
#define VV_SPRING(stiffness, damping) ((VividCurve){VV_CURVE_SPRING, (stiffness), (damping), 0, 0})

/* Maps progress from zero to one through a curve. */
float vivid_ease(VividEase ease, float progress);
float vivid_curve(VividCurve curve, float progress);
float vivid_bezier(float x1, float y1, float x2, float y2, float progress);
/* Equal jumps, such as for a sprite sheet. */
float vivid_steps(unsigned count, float progress);

/* Critically damped spring with a nonzero key and response in seconds. */
float vivid_spring(Vivid *ui, VividKey key, float target, float response);
/* A spring with bounce. Damping of one doesn't overshoot. */
float vivid_bounce(Vivid *ui, VividKey key, float target, float response, float damping);
/* Moves from the last target to a new one over a duration in seconds. */
float vivid_tween(Vivid *ui, VividKey key, float target, float duration, VividEase ease);
float vivid_tween_curve(Vivid *ui, VividKey key, float target, float duration, VividCurve curve);
VividColor vivid_tween_color(Vivid *ui, VividKey key, VividColor target, float duration);
/* Progress from zero to one since the key first appeared. */
float vivid_enter(Vivid *ui, VividKey key, float duration, VividEase ease);
float vivid_enter_curve(Vivid *ui, VividKey key, float duration, VividCurve curve);
/* Repeating progress from zero to one, at up to 60 frames a second. */
float vivid_cycle(Vivid *ui, float period);

/* The frame's time in seconds. */
double vivid_time(const Vivid *ui);
/* Requests another frame as soon as possible, or at a time. */
void vivid_animate(Vivid *ui);
void vivid_animate_at(Vivid *ui, double time);
/* True when the system asks for less motion. Springs and tweens then jump to their targets. */
bool vivid_reduced_motion(const Vivid *ui);

#endif
