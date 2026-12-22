#ifndef VIVID_D3D_H
#define VIVID_D3D_H
#include "../internal.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

typedef struct VvD3d VvD3d;
VvD3d *vv_d3d_open(HWND hwnd, unsigned capacity);
bool vv_d3d_software(const VvD3d *d);
void vv_d3d_close(VvD3d *d);
int vv_d3d_draw(VvD3d *d, const Vivid *ui, unsigned w, unsigned h);
#endif
