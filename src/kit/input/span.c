#include "input.h"

enum { WHOLE = 100, MARGIN = 2 };

VvSpan vv_span(Vivid *ui, VividKey scroll, size_t count, float gap, float room, int64_t reveal,
               VvHeight height, const void *context) {
    if (count <= WHOLE) return (VvSpan){0, count, 0, 0};
    VividRect view;
    if (vivid_rect(ui, scroll, &view)) room = view.h;
    float at = vivid_scroll_offset(ui, scroll).y;
    double y = 0;
    if (reveal >= 0 && (size_t)reveal < count) {
        for (size_t i = 0; i < (size_t)reveal; ++i) y += height(context, i) + gap;
        const float top = (float)y, bottom = top + height(context, (size_t)reveal);
        const float to = top < at ? top : bottom + 2 * gap + 8 > at + room ? bottom + 2 * gap + 8 - room : at;
        if (to != at) vivid_scroll_set(ui, scroll, (VividPoint){0, at = fmaxf(0, to)});
    }
    VvSpan s = {0};
    bool begun = false;
    y = 0;
    for (size_t i = 0; i < count; ++i) {
        const double next = y + height(context, i) + gap;
        if (!begun && (next > at || i + 1 == count)) {
            begun = true;
            s.first = i > MARGIN ? i - MARGIN : 0;
        }
        if (y < at + room) s.last = i + 1;
        y = next;
    }
    if (s.last <= s.first) s.first = s.last > 8 * MARGIN ? s.last - 8 * MARGIN : 0;
    s.last = s.last + MARGIN < count ? s.last + MARGIN : count;
    double above = 0, below = 0;
    for (size_t i = 0; i < s.first; ++i) above += height(context, i) + gap;
    for (size_t i = s.last; i < count; ++i) below += height(context, i) + gap;
    s.above = (float)fmax(0, above - gap);
    s.below = (float)fmax(0, below - gap);
    return s;
}
