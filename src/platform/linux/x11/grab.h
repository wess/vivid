#ifndef VIVID_X11_GRAB_H
#define VIVID_X11_GRAB_H

#include "picture.h"

/* A connection of its own, so that any one thread can do it. */
typedef struct X11Grab X11Grab;

void x11_grab_load(void); /* Call it on the main thread first. */
X11Grab *x11_grab_open(const char *server);
void x11_grab_close(X11Grab *grab);
Display *x11_grab_display(const X11Grab *grab);
bool x11_grab_lost(const X11Grab *grab);
bool x11_grab_read(X11Grab *grab, int x, int y, X11Picture *to, bool pointer);

#endif
