#include "part.h"

static float percent(float value) { return value > 0 ? fminf(value, 100) : 0; }

VvPart *vv_parts(Vivid *ui, const VividProgressPart *parts, size_t *count, float value, VividColor color) {
    const VividTheme *t = vivid_theme(ui);
    const bool one = !parts;
    size_t n = one ? 1 : *count, kept = 0;
    *count = 0;
    if (!n || n > VV_MAX_NODES) return NULL;
    VvPart *out = vv_alloc(&ui->arena, n * sizeof(*out));
    if (!out) { ui->overflow = true; return NULL; }
    float left = 1;
    for (size_t i = 0; i < n; ++i) {
        const float share = fminf(left, percent(one ? value : parts[i].value) / 100);
        if (!(share > 0)) continue;
        out[kept++] = (VvPart){share, vv_solid(t, one ? color : parts[i].color), one ? NULL : parts[i].label};
        left -= share;
    }
    *count = kept;
    return out;
}
