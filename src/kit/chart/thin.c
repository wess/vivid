#include "chart.h"

static void add(VvVertex *out, size_t *n, size_t at, double value, bool *gap) {
    if (*n && out[*n - 1].at >= at) return;
    out[(*n)++] = (VvVertex){at, vv_chart_safe(value), *gap || !*n};
    *gap = false;
}

VvVertex *vv_chart_thin(Vivid *ui, VvValue value, const void *source, size_t count,
                        size_t columns, size_t *length) {
    const bool whole = count / 4 < columns;
    const size_t room = whole ? count : columns * 4;
    VvVertex *out = room && columns ? vv_alloc(&ui->arena, room * sizeof(*out)) : NULL;
    size_t n = 0;
    bool gap = true;
    *length = 0;
    if (!out) return NULL;
    if (whole) {
        for (size_t i = 0; i < count; ++i) {
            const double v = value(source, i);
            if (isfinite(v)) add(out, &n, i, v, &gap); else gap = true;
        }
        *length = n;
        return out;
    }
    const size_t each = count / columns, more = count % columns;
    for (size_t c = 0, i = 0; c < columns; ++c) {
        const size_t end = i + each + (c < more);
        VvVertex first = {0}, last = {0}, low = {0}, high = {0};
        bool any = false, broken = false;
        for (; i < end; ++i) {
            const double v = value(source, i);
            if (!isfinite(v)) { broken = true; continue; }
            const VvVertex here = {i, v, false};
            if (!any) { first = low = high = here; gap |= broken; broken = false; any = true; }
            if (v < low.value) low = here;
            if (v > high.value) high = here;
            last = here;
        }
        if (!any) { gap = true; continue; }
        const bool rises = low.at < high.at;
        add(out, &n, first.at, first.value, &gap);
        add(out, &n, rises ? low.at : high.at, rises ? low.value : high.value, &gap);
        add(out, &n, rises ? high.at : low.at, rises ? high.value : low.value, &gap);
        add(out, &n, last.at, last.value, &gap);
        gap = last.at + 1 != end;
    }
    *length = n;
    return out;
}
