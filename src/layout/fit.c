#include "../internal.h"

static bool some(float w, float h) { return w > 0 && h > 0 && isfinite(w) && isfinite(h); }

VividRect vivid_fit(VividSize size, VividRect box, VividFit fit) {
    if (!some(size.w, size.h) || !some(box.w, box.h)) return (VividRect){box.x, box.y, 0, 0};
    if (fit == VV_FIT_FILL) return box;
    const float x = box.w / size.w, y = box.h / size.h;
    float scale = fit == VV_FIT_COVER ? fmaxf(x, y) : fminf(x, y);
    if (fit == VV_FIT_NONE || (fit == VV_FIT_DOWN && scale > 1)) scale = 1;
    const float w = size.w * scale, h = size.h * scale;
    if (!some(w, h)) return (VividRect){box.x, box.y, 0, 0};
    return (VividRect){box.x + (box.w - w) / 2, box.y + (box.h - h) / 2, w, h};
}
