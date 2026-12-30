#ifndef VV_KIT_FIGURE_H
#define VV_KIT_FIGURE_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    unsigned decimals;
    bool trim;
    bool group;
    const char *prefix, *suffix;
} VvFigure;
/* Room of 64 bytes is enough without a prefix or suffix. */
char *vv_figure(char *out, size_t room, double value, VvFigure style);
unsigned vv_figure_places(double step);

#endif
