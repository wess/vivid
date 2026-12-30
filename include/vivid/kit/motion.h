#ifndef VIVID_KIT_MOTION_H
#define VIVID_KIT_MOTION_H

#include <vivid/animate.h>
#include <vivid/kit/base.h>

/* Give each its own key when several share a parent. A curve goes before the ease, and a spring
   sets the duration unless there is one. Each sends VV_CHANGE when it comes to rest. */

/* Plays an entrance once, when it first appears. The value of its event is one, at the end. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VividEffect effect;
    float duration, delay, distance; /* 0.2 seconds and 8 points by default. */
    VividEase ease;
    VividCurve curve;
    VividFlow flow;
    float gap;
    VividAlign align;
} VividTransition;
VividId vivid_transition(Vivid *ui, VividId parent, VividTransition p);
#define Transition(...) VV_MAKE(vivid_transition, VividTransition, __VA_ARGS__)

/* Builds its children until the exit has finished, so the content must still exist then. Value is
   one when it is fully shown, and zero when it is hidden. */
typedef struct {
    VV_BOX;
    VV_SEND;
    bool open;
    VividEffect effect;
    float duration, distance; /* 0.18 seconds and 8 points by default. */
    VividEase ease;
    VividCurve curve;
    VividFlow flow;
    float gap;
    VividAlign align;
} VividPresence;
VividId vivid_presence(Vivid *ui, VividId parent, VividPresence p);
#define Presence(...) VV_MAKE(vivid_presence, VividPresence, __VA_ARGS__)

/* Opens and closes by its height, which follows from its children. Its events are those of
   Presence. */
typedef struct {
    VV_BOX;
    VV_SEND;
    bool open;
    float duration; /* 0.18 seconds by default. */
    VividEase ease;
    VividCurve curve;
    float gap;
    VividAlign align; /* VV_STRETCH by default. */
} VividCollapse;
VividId vivid_collapse(Vivid *ui, VividId parent, VividCollapse p);
#define Collapse(...) VV_MAKE(vivid_collapse, VividCollapse, __VA_ARGS__)

/* Plays once unless a player controls it. Value is zero when it starts to move, and one when it
   reaches the end. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const VividMotion *motion;
    const VividSequence *sequence;
    const VividPlayer *player;
    VividFlow flow;
    float gap;
    VividAlign align;
} VividAnimated;
VividId vivid_animated(Vivid *ui, VividId parent, VividAnimated p);
#define Animated(...) VV_MAKE(vivid_animated, VividAnimated, __VA_ARGS__)

#endif
