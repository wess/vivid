#ifndef VV_KIT_HOVER_H
#define VV_KIT_HOVER_H

#include "../kit.h"

typedef struct {
    bool over, open, hidden;
    double since;
    uint64_t frame;
} VvHover;
bool vv_hover(Vivid *ui, VvHover *hover, bool over, double open_delay, double close_delay);
VividKey vv_hover_from(const Vivid *ui, VividId parent, const char *from);

static inline double vv_delay(float seconds, double usual) {
    return seconds > 0 ? (double)seconds : seconds < 0 ? 0 : usual;
}

#endif
