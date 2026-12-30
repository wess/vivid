#ifndef VIVID_CAPTURE_H
#define VIVID_CAPTURE_H

#include <vivid/video.h>

/* Films a display into a feed. The system asks the person for permission the first time. */
typedef struct VividCapture VividCapture;

typedef enum {
    VV_CAPTURE_STARTING, /* The system may be asking for permission. */
    VV_CAPTURE_RUNNING,
    VV_CAPTURE_REFUSED, /* No permission. On macOS it is given in System Settings. */
    VV_CAPTURE_FAILED,
    VV_CAPTURE_STOPPED /* The person or the system ended it. */
} VividCaptureStage;

typedef struct {
    unsigned display;    /* A place in the list of vivid_displays. */
    unsigned rate;       /* The most frames in a second. 30 by default. */
    unsigned width;      /* Scales the picture down to this many pixels. The display's own by default. */
    bool hide_cursor;
    unsigned action; /* Sends a VV_MESSAGE when the stage changes. */
} VividCaptureOptions;

/* False where Vivid can't film the screen, such as on Wayland. */
bool vivid_capture_available(const Vivid *ui);
/* The feed can be freed while this runs. NULL when the system has no way to do it. */
VividCapture *vivid_capture(Vivid *ui, VividFeed *feed, VividCaptureOptions options);
VividCaptureStage vivid_capture_stage(VividCapture *capture);
/* Why it failed. It lasts as long as the capture. */
const char *vivid_capture_error(VividCapture *capture);
/* Ends it and frees it. The feed keeps its last picture. */
void vivid_capture_stop(VividCapture *capture);

#endif
