#ifndef VIVID_WIN_FILM_H
#define VIVID_WIN_FILM_H

#include "host.h"
#include "../../capture/capture.h"

#include <d3d11.h>
#include <dxgi1_2.h>

/* Each pixel keeps a part of the screen, adds a color, then inverts a part of the result. */
typedef struct { uint8_t color[3], cover, flip[3]; } WinDot;
typedef struct {
    WinDot *dots;
    unsigned width, height, capacity;
    int x, y;
    bool visible;
} WinPointer;

bool win_pointer_shape(WinPointer *pointer, const uint8_t *bytes, size_t n,
                       const DXGI_OUTDUPL_POINTER_SHAPE_INFO *shape);
void win_pointer_draw(const WinPointer *pointer, uint8_t *bgra, unsigned width, unsigned height,
                      unsigned whole_w, unsigned whole_h);

void win_resize(const uint8_t *from, size_t stride, unsigned from_w, unsigned from_h, DXGI_MODE_ROTATION turn,
                uint8_t *to, unsigned width, unsigned height);

#endif
