#ifndef VIVID_TYPES_H
#define VIVID_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef struct Vivid Vivid;
typedef uint32_t VividId;
typedef uint64_t VividKey;

typedef struct { float x, y; } VividPoint;
typedef struct { float w, h; } VividSize;
typedef struct { float x, y, w, h; } VividRect;
typedef struct { float r, g, b, a; } VividColor;
typedef struct { float top, right, bottom, left; } VividEdges;
typedef struct { float top_left, top_right, bottom_right, bottom_left; } VividCorners;

/* Lengths: zero for intrinsic size, points above zero, flex weights below zero. */
#define VV_AUTO 0.0f
#define VV_FILL (-1.0f)
#define VV_FLEX(weight) (-(float)(weight))
/* A margin that absorbs free space, as in CSS. */
#define VV_PUSH 1e9f

#define VV_ROOT ((VividId)0)
#define VV_NONE UINT32_MAX /* No node was added. Children of it are skipped. */

#define VV_COLOR(rgb) vivid_color(UINT32_C(rgb), 1.0f)
#define VV_RGBA(rgb, alpha) vivid_color(UINT32_C(rgb), (alpha))
#define VV_EDGES(top, right, bottom, left) ((VividEdges){(top), (right), (bottom), (left)})
#define VV_XY(x, y) ((VividEdges){(y), (x), (y), (x)})

typedef struct {
    uint32_t index;
    uint64_t generation;
} VividImage;

VividColor vivid_color(uint32_t rgb, float alpha);
/* Hue in degrees. Saturation, lightness and alpha from zero to one. */
VividColor vivid_hsl(float hue, float saturation, float lightness, float alpha);
/* Reads #rgb, #rrggbb, #rrggbbaa, rgb(), rgba(), hsl(), hsla() or a CSS color name. */
bool vivid_css(const char *text, VividColor *color);
VividColor vivid_mix(VividColor from, VividColor to, float amount);
VividColor vivid_alpha(VividColor color, float alpha);
/* WCAG contrast ratio, from 1 to 21. */
float vivid_contrast(VividColor ink, VividColor fill);

/* Stable identifiers. An empty name has no key. */
VividKey vivid_key(const char *name);
VividKey vivid_subkey(VividKey key, const char *part);
VividKey vivid_indexkey(VividKey key, uint64_t index);

#endif
