#include "slider.h"

void vv_slider_settle(VvTrack *t) {
    if (!isfinite(t->min) || !isfinite(t->max) || !isfinite(t->max - t->min) ||
            (t->min == 0 && t->max == 0)) {
        t->min = 0;
        t->max = 100;
    }
    if (t->max < t->min) t->max = t->min;
    if (!(t->step > 0) || !isfinite(t->step)) t->step = 1;
    if (!(t->gap > 0)) t->gap = 0;
    t->gap = fmin(t->gap, t->max - t->min);
    if (!t->pair) {
        t->low = t->min;
        t->high = vv_slider_snap(t, t->high);
        return;
    }
    const double a = vv_slider_snap(t, fmin(t->low, t->high)), b = vv_slider_snap(t, fmax(t->low, t->high));
    t->low = fmin(a, t->max - t->gap);
    t->high = fmax(b, t->low + t->gap);
}

double vv_slider_snap(const VvTrack *t, double raw) {
    if (!(raw > t->min)) return t->min;
    if (raw >= t->max) return t->max;
    return fmin(t->min + round((raw - t->min) / t->step) * t->step, t->max);
}

double vv_slider_step(const VvTrack *t, double from, int count) {
    const double at = (from - t->min) / t->step, slack = 1e-6;
    const double whole = count < 0 ? ceil(at - slack) : floor(at + slack);
    return fmax(t->min, fmin(t->min + (whole + count) * t->step, t->max));
}

void vv_slider_move(VvTrack *t, bool high, double raw) {
    const double to = vv_slider_snap(t, raw);
    if (!t->pair) t->high = to;
    else if (high) t->high = fmax(to, fmin(t->low + t->gap, t->max));
    else t->low = fmin(to, fmax(t->high - t->gap, t->min));
}

float vv_slider_x(const VvTrack *t, VividRect r, double value) {
    const double span = t->max - t->min;
    const float at = span > 0 ? (float)((value - t->min) / span) : 0;
    return r.x + t->thumb / 2 + vv_clamp(at, 0, 1) * fmaxf(0, r.w - t->thumb);
}

double vv_slider_value(const VvTrack *t, VividRect r, float x) {
    const float room = r.w - t->thumb;
    const float at = room > 0 ? vv_clamp((x - r.x - t->thumb / 2) / room, 0, 1) : 0;
    return t->min + (double)at * (t->max - t->min);
}

static void marks(Vivid *ui, const VvTrack *t, VividRect r, float middle) {
    float free_from = r.x - 1000;
    for (size_t i = 0; i < t->mark_count; ++i) {
        const VividSliderMark *m = &t->marks[i];
        if (!(m->value >= t->min && m->value <= t->max)) continue;
        const float x = vv_slider_x(t, r, m->value);
        const bool passed = m->value >= t->low && m->value <= t->high;
        vivid_draw_circle(ui, (VividPoint){x, middle}, t->bar / 2 + 1, passed ? t->accent : t->rail);
        vivid_draw_circle(ui, (VividPoint){x, middle}, fmaxf(1, t->bar / 2 - 1), t->knob);
        if (!m->label) continue;
        const VividText text = {.text = m->label, .font = t->font, .size = t->letters, .line_height = 1.3f};
        const float w = vivid_measure(ui, &text, 0).w,
            left = vv_clamp(x - w / 2, r.x, fmaxf(r.x, r.x + r.w - w));
        if (left < free_from) continue;
        vivid_draw_text(ui, (VividPoint){left, r.y + t->thumb + 6}, &text, 0, t->ink);
        free_from = left + w + 4;
    }
}

static void end(Vivid *ui, const VvTrack *t, VividRect r, float middle, double value, bool ringed) {
    const VividPoint at = {vv_slider_x(t, r, value), middle};
    if (ringed) vivid_draw_arc(ui, at, t->thumb / 2 + 4, 2, 0, 360, t->accent);
    vivid_draw_circle(ui, at, t->thumb / 2, t->accent);
    vivid_draw_circle(ui, at, t->thumb / 2 - 2, t->knob);
}

void vv_slider_paint(Vivid *ui, VividRect r, void *context) {
    const VvTrack *t = context;
    const float middle = r.y + (t->thumb + 4) / 2, top = middle - t->bar / 2;
    const float from = t->pair ? vv_slider_x(t, r, t->low) : r.x, to = vv_slider_x(t, r, t->high);
    vivid_draw_rect(ui, (VividRect){r.x, top, r.w, t->bar}, t->rail, t->bar / 2);
    if (to > from) vivid_draw_rect(ui, (VividRect){from, top, to - from, t->bar}, t->accent, t->bar / 2);
    marks(ui, t, r, middle);
    if (t->pair && t->ringed != 0) end(ui, t, r, middle, t->low, false);
    end(ui, t, r, middle, t->high, t->ringed == 1);
    if (t->pair && t->ringed == 0) end(ui, t, r, middle, t->low, true);
}
