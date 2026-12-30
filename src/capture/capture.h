#ifndef VV_CAPTURE_VIEW_H
#define VV_CAPTURE_VIEW_H

#include "../internal.h"
#include "../task/thread.h"
#include <vivid/capture.h>

struct VividCapture {
    VvLock lock;
    atomic_uint references;
    VividCaptureOptions options;
    VividCaptureStage stage;
    char error[160];
    bool stopped; /* The application has let go. Read it with the lock held. */
    VividFeed *feed;
    VividSender *sender;
    const VvCaptureHost *host;
    void *native; /* From malloc, and freed with the capture. */
};

struct VvCaptureHost {
    /* Starts on the main thread and may answer from any thread. */
    bool (*start)(void *host, VividCapture *capture);
    void (*stop)(VividCapture *capture);
};

VividCapture *vv_capture_keep(VividCapture *capture);
void vv_capture_drop(VividCapture *capture);
/* Any thread. Nothing arrives after vivid_capture_stop returns. */
void vv_capture_send(VividCapture *capture, const VividFrameData *frame);
/* Any thread. The error can be NULL. */
void vv_capture_stage(VividCapture *capture, VividCaptureStage stage, const char *error);

#endif
