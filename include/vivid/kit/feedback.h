#ifndef VIVID_KIT_FEEDBACK_H
#define VIVID_KIT_FEEDBACK_H

#include <vivid/kit/base.h>

/* A message in the page. It can take a block, which goes under the message. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *message, *title;
    const char *icon;
    VividVariant variant; /* VV_LIGHT by default. */
    VividColor color;
    bool closable; /* Shows a button that sends VV_DISMISS. */
} VividAlert;
VividId vivid_alert(Vivid *ui, VividId parent, VividAlert p);
#define Alert(...) VV_MAKE_TEXT(vivid_alert, VividAlert, message, __VA_ARGS__)

typedef enum { VV_LOADER_DOTS, VV_LOADER_BARS, VV_LOADER_RING } VividLoaderKind;
/* Shows that something is happening. It costs nothing while it is scrolled out of view. */
typedef struct {
    VV_BOX;
    const char *label; /* Describes the wait. "Loading" by default. */
    VividLoaderKind kind;
    VividScale size; /* VV_MD by default. */
    VividColor color;
} VividLoader;
VividId vivid_loader(Vivid *ui, VividId parent, VividLoader p);
#define Loader(...) VV_MAKE(vivid_loader, VividLoader, __VA_ARGS__)

/* A raised card with a message, as in a list of notifications. It can take a block, which goes
   under the message. Vivid_toast shows such cards over the window. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *message, *title;
    const char *icon;
    VividColor color;
    bool closable; /* Shows a button that sends VV_DISMISS. */
} VividNotification;
VividId vivid_notification(Vivid *ui, VividId parent, VividNotification p);
#define Notification(...) VV_MAKE_TEXT(vivid_notification, VividNotification, message, __VA_ARGS__)

/* A part of a Progress or a RingProgress. */
typedef struct {
    float value; /* Percent of the whole. */
    VividColor color;
    const char *label;
} VividProgressPart;

/* A bar that fills up. */
typedef struct {
    VV_BOX;
    float value;             /* From 0 to 100. */
    const char *label;       /* Describes the bar. One of 14 points or more also draws it. */
    VividColor color;
    VividScale size;         /* 4, 6, 8, 12 or 16 points high. VV_MD by default. */
    VividScale radius;       /* Round ends by default. */
    bool striped;
    bool animated; /* Moves the stripes. */
    const VividProgressPart *parts; /* Several values in one bar. They replace value. */
    size_t part_count;
} VividProgress;
VividId vivid_progress(Vivid *ui, VividId parent, VividProgress p);
#define Progress(...) VV_MAKE(vivid_progress, VividProgress, __VA_ARGS__)

/* A ring that fills up. It can take a block, which goes in the middle. */
typedef struct {
    VV_BOX;
    float value;        /* From 0 to 100. */
    const char *label;  /* In the middle. The percentage by default, and nothing when empty. */
    float size;         /* 80 points by default. */
    float thickness;    /* A tenth of the size by default. */
    bool round;         /* Rounds the ends. */
    VividColor color;
    const VividProgressPart *parts; /* Several values in one ring. They replace value. */
    size_t part_count;
} VividRingProgress;
VividId vivid_ringprogress(Vivid *ui, VividId parent, VividRingProgress p);
#define RingProgress(...) VV_MAKE(vivid_ringprogress, VividRingProgress, __VA_ARGS__)

/* Seconds that a toast stays. */
#define VV_TOAST_STAY (-1.0f) /* Until it is closed. */
typedef struct {
    const char *message, *title;
    const char *icon;
    VividColor color;
    float seconds;      /* Zero selects the stack's time. */
    const char *button; /* A button that sends VV_PRESS and closes the toast. */
    unsigned action;    /* For the button. */
    int64_t index;
    uint64_t replace; /* The toast to change. Its time starts again. */
} VividToast;
/* Call it from update or a handler. Returns the toast's identifier, or zero without memory. The
   window needs a ToastStack in its view. */
uint64_t vivid_toast(Vivid *ui, VividToast toast);
bool vivid_toast_close(Vivid *ui, uint64_t toast);
void vivid_toast_clear(Vivid *ui);
size_t vivid_toast_count(Vivid *ui); /* Including those that wait for room. */

typedef enum {
    VV_TOAST_TOPRIGHT, VV_TOAST_TOP, VV_TOAST_TOPLEFT, VV_TOAST_BOTTOMRIGHT, VV_TOAST_BOTTOM, VV_TOAST_BOTTOMLEFT
} VividToastPlace;
/* Shows the window's toasts over everything else. Put one in each window's view. Their time
   stops while the pointer or keyboard focus is on one of them. */
typedef struct {
    VV_BOX; /* The width is that of a toast, 320 by default. */
    VividToastPlace place;
    unsigned limit;      /* Toasts on screen. The others wait. Five by default. */
    float seconds;       /* The time of toasts that don't set one, or VV_TOAST_STAY. Four by default. */
} VividToastStack;
VividId vivid_toaststack(Vivid *ui, VividId parent, VividToastStack p);
#define ToastStack(...) VV_MAKE(vivid_toaststack, VividToastStack, __VA_ARGS__)

#endif
