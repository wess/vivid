#ifndef VIVID_X11_PICTURE_H
#define VIVID_X11_PICTURE_H

#include "x11.h"

typedef struct { uint8_t *pixels; unsigned w, h; } X11Picture;

void x11_picture_read(X11Picture *to, XImage *image, const Visual *visual);
/* X gives each pixel a long. */
void x11_picture_pointer(X11Picture *to, const unsigned long *pixels, unsigned w, unsigned h, int x, int y);
void x11_picture_shrink(X11Picture *to, const X11Picture *from);

#endif
