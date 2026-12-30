#ifndef VIVID_VIDEO_H
#define VIVID_VIDEO_H

#include <vivid/types.h>

/* A feed holds the newest frame only, so a slow window drops frames instead of falling behind. Any
   thread can send. */
typedef struct VividFeed VividFeed;

typedef enum {
    VV_PIXELS_RGBA, VV_PIXELS_BGRA, /* Straight alpha. */
    VV_PIXELS_I420, /* Planes of Y, U and V. */
    VV_PIXELS_NV12  /* A plane of Y, and one with U and V in turns. */
} VividPixels;

typedef struct {
    VividPixels format;
    unsigned width, height;
    const uint8_t *planes[3];
    size_t strides[3]; /* Bytes from row to row. Zero means that rows have no gap. */
    bool bt709;        /* The colors of HD video. BT.601 by default. */
    bool full;         /* Y, U and V use the full range from 0 to 255. */
    bool opaque;       /* Ignores alpha, which saves work. */
} VividFrameData;

VividFeed *vivid_feed(void);
/* Free it once no view shows it. Handles from vivid_feed_share live on until they are freed too. */
void vivid_feed_free(VividFeed *feed);
/* Another handle for a second thread, which frees it too. */
VividFeed *vivid_feed_share(VividFeed *feed);
/* Copies the frame. Returns false for sizes or strides that make no sense. */
bool vivid_feed_send(VividFeed *feed, const VividFrameData *frame);
void vivid_feed_clear(VividFeed *feed);

typedef struct { uint64_t sent, shown, dropped; unsigned width, height; } VividFeedStats;
VividFeedStats vivid_feed_stats(VividFeed *feed);

/* The newest frame as an image, for drawing it yourself. The window that asked last is rebuilt
   when a new frame arrives. Zero while there is none. */
VividImage vivid_feed_image(Vivid *ui, VividFeed *feed);

#endif
