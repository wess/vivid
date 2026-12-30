#ifndef VIVID_KIT_MEDIA_H
#define VIVID_KIT_MEDIA_H

#include <vivid/draw.h>
#include <vivid/kit/base.h>
#include <vivid/video.h>
#include <vivid/web.h>

/* Keeps the shape of the video when it has no height. Sends VV_CHANGE for the first frame, and for
   each one of another size, with its pixels in x and y. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VividFeed *feed;
    const char *label;
    VividFit fit;            /* VV_FIT_CONTAIN by default. */
    bool stretch;            /* Fills the view and ignores the shape of the video. */
    VividColor background;   /* Behind the video. The surface color by default. */
    VividScale radius;
    const char *placeholder; /* Shown before the first frame. "No signal" by default. */
} VividVideoView;
VividId vivid_videoview(Vivid *ui, VividId parent, VividVideoView p);
#define VideoView(...) VV_MAKE_TEXT(vivid_videoview, VividVideoView, feed, __VA_ARGS__)

/* One thing in a scene, in the scene's own units. It is an image when it has one, and otherwise a
   rectangle. */
typedef struct {
    VividRect rect;
    VividColor fill, outline;
    float radius, border;
    VividImage image;
    VividRect source;        /* A part of the image, from zero to one. All of it by default. */
    float fade;              /* Zero is opaque and one invisible. */
} VividSprite;

/* Many simple things in a few batches, without a node for each. The application moves things by
   changing the list. */
typedef struct {
    VV_BOX; /* 240 points high by default. */
    const VividSprite *sprites; /* Drawn in order. They must stay valid during the frame. */
    size_t count;
    const char *label;
    VividSize size;          /* The size of the world. */
    VividFit fit;            /* VV_FIT_CONTAIN by default. */
    bool stretch;            /* Fills the view and ignores the shape of the world. */
    bool pixelated;          /* Puts edges on whole pixels, for tiles and pixel art. */
    VividColor background;
    VividPaint paint;
    void *context;
} VividGpuView;
VividId vivid_gpuview(Vivid *ui, VividId parent, VividGpuView p);
#define GpuView(...) VV_MAKE(vivid_gpuview, VividGpuView, __VA_ARGS__)
/* From a point in the window, such as an event's, to one in the world. */
VividPoint vivid_gpuview_point(VividRect view, VividSize world, VividFit fit, bool stretch, VividPoint at);

/* A web page. It fills its parent, and is 320 points high when nothing else sets its height. */
typedef struct {
    VV_BOX;
    VividWeb *web;
    const char *label;
    bool plain; /* No border and no round corners. */
    VividScale radius;
    const char *placeholder; /* Shown where there is no web engine. */
} VividWebView;
VividId vivid_webview(Vivid *ui, VividId parent, VividWebView p);
#define WebView(...) VV_MAKE_TEXT(vivid_webview, VividWebView, web, __VA_ARGS__)

#endif
