#include "animate.h"

static VividMotion preset(const VividTrack (*all)[2], VividEffect effect, float distance, float duration) {
    if ((unsigned)effect > VV_SLIDE_RIGHT) effect = VV_FADE;
    return (VividMotion){.tracks = all[effect], .count = effect == VV_FADE ? 1 : 2, .duration = duration,
                         .travel = distance != 0 ? distance : 8};
}

#define ENTER {VV_PROP_OPACITY, .from = 0, .to = 1}
#define EXIT {VV_PROP_OPACITY, .from = 1, .to = 0}

VividMotion vivid_motion_enter(VividEffect effect, float distance) {
    static const VividTrack all[][2] = {
        [VV_FADE] = {ENTER}, [VV_SLIDE_UP] = {ENTER, {VV_PROP_Y, .from = 1}}, [VV_SLIDE_DOWN] = {ENTER,
            {VV_PROP_Y, .from = -1}}, [VV_SLIDE_LEFT] = {ENTER, {VV_PROP_X, .from = 1}},
            [VV_SLIDE_RIGHT] = {ENTER, {VV_PROP_X, .from = -1}}};
    return preset(all, effect, distance, 0.2f);
}

VividMotion vivid_motion_exit(VividEffect effect, float distance) {
    static const VividTrack all[][2] = {
        [VV_FADE] = {EXIT}, [VV_SLIDE_UP] = {EXIT, {VV_PROP_Y, .to = -1}}, [VV_SLIDE_DOWN] = {EXIT,
            {VV_PROP_Y, .to = 1}}, [VV_SLIDE_LEFT] = {EXIT, {VV_PROP_X, .to = -1}}, [VV_SLIDE_RIGHT] = {EXIT,
            {VV_PROP_X, .to = 1}}};
    return preset(all, effect, distance, 0.16f);
}

VividMotion vivid_motion_pulse(void) {
    static const VividTrack track = {VV_PROP_OPACITY, .from = 1, .to = 0.45f};
    return (VividMotion){.tracks = &track, .count = 1, .duration = 0.9f, .ease = VV_EASE_IN_OUT_SINE,
                         .loops = VV_FOREVER, .alternate = true};
}
