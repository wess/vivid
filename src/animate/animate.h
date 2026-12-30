#ifndef VV_ANIMATE_H
#define VV_ANIMATE_H

#include "../internal.h"
#include <vivid/animate.h>

float vv_visibility(Vivid *ui, VividKey key, bool open, float duration, VividCurve curve, VividEase ease);

VividPose vv_motion_pose(const VividMotion *motion, double seconds);
VividPose vv_sequence_pose(const VividSequence *sequence, double seconds);
double vv_player_time(Vivid *ui, const VividPlayer *player, float length);

#endif
