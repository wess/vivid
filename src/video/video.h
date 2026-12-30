#ifndef VV_VIDEO_H
#define VV_VIDEO_H

#include "../internal.h"
#include <vivid/video.h>

bool vv_frame_valid(VividFrameData *frame);
/* Writes premultiplied RGBA without gaps between rows. */
void vv_frame_convert(const VividFrameData *frame, uint8_t *out);

#endif
