#include "slider.h"

typedef enum { NOTHING, LOW, HIGH, BOTH } Part;
typedef struct {
    Part part;
    bool high, moved;
    float at, offset;
    double low, up;
} Grab;

static Grab *grab(Vivid *ui, const VvSlider *s) {
    return vivid_state(ui, vivid_subkey(s->wire.key, "grab"), sizeof(Grab), NULL);
}

VividKey vv_slider_end(const VvSlider *s, bool high) {
    return s->track.pair ? vivid_subkey(s->wire.key, high ? "high" : "low") : s->wire.key;
}

bool vv_slider_high(Vivid *ui, const VvSlider *s) {
    const Grab *g = grab(ui, s);
    return !s->track.pair || (g && g->high);
}

static void change(Vivid *ui, const VvSlider *s, VvTrack next) {
    if (next.low == s->track.low && next.high == s->track.high) return;
    double both[2] = {next.low, next.high};
    if (!next.pair)
        vv_send(ui, &s->wire, (VividEvent){.kind = VV_CHANGE, .value = (float)next.high, .data = &both[1]});
    else
        vv_send(ui, &s->wire, (VividEvent){.kind = VV_CHANGE, .value = (float)next.low,
            .value_x = (float)next.high, .data = both});
}

static void move(Vivid *ui, const VvSlider *s, bool high, double raw) {
    VvTrack next = s->track;
    vv_slider_move(&next, high, raw);
    change(ui, s, next);
}

static void shift(Vivid *ui, const VvSlider *s, const Grab *g, double by) {
    VvTrack next = s->track;
    by = fmax(next.min - g->low, fmin(round(by / next.step) * next.step, next.max - g->up));
    next.low = g->low + by;
    next.high = g->up + by;
    change(ui, s, next);
}

static bool nearest(const VvTrack *t, double raw) {
    return !t->pair || raw >= t->high || (raw > t->low && raw - t->low >= t->high - raw);
}

static void down(Vivid *ui, const VvSlider *s, Grab *g, VividRect r, float x) {
    const VvTrack *t = &s->track;
    const float reach = t->thumb / 2 + 1, low = vv_slider_x(t, r, t->low), high = vv_slider_x(t, r, t->high);
    const bool on_high = fabsf(x - high) <= reach, on_low = t->pair && fabsf(x - low) <= reach;
    *g = (Grab){.high = g->high, .at = x, .low = t->low, .up = t->high};
    if (on_high || on_low) {
        g->high = on_high && !(on_low && t->low >= t->max);
        g->part = g->high ? HIGH : LOW;
        g->offset = x - (g->high ? high : low);
    } else if (t->pair && x > low && x < high) {
        g->part = BOTH;
        return;
    } else {
        const double raw = vv_slider_value(t, r, x);
        g->high = nearest(t, raw);
        g->part = g->high ? HIGH : LOW;
        move(ui, s, g->high, raw);
    }
    vv_focus(ui, vv_lookup(ui, vv_slider_end(s, g->high)), false);
}

static void drag(Vivid *ui, const VvSlider *s, Grab *g, VividRect r, float x) {
    const VvTrack *t = &s->track;
    if (g->part == BOTH) {
        g->moved |= fabsf(x - g->at) > 2;
        if (g->moved && r.w > t->thumb)
            shift(ui, s, g, (double)((x - g->at) / (r.w - t->thumb)) * (t->max - t->min));
    } else if (g->part) move(ui, s, g->part == HIGH, vv_slider_value(t, r, x - g->offset));
}

static bool keys(Vivid *ui, const VvSlider *s, Grab *g, const VividEvent *e) {
    const VvTrack *t = &s->track;
    const bool high = vv_slider_high(ui, s);
    const double from = high ? t->high : t->low;
    const int big = e->modifiers & VV_SHIFT ? 10 : 1;
    if (e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER)) return false;
    switch (e->keyboard) {
        case VV_LEFT: case VV_DOWN: move(ui, s, high, vv_slider_step(t, from, -big)); return true;
        case VV_RIGHT: case VV_UP: move(ui, s, high, vv_slider_step(t, from, big)); return true;
        case VV_PAGE_DOWN: move(ui, s, high, vv_slider_step(t, from, -10)); return true;
        case VV_PAGE_UP: move(ui, s, high, vv_slider_step(t, from, 10)); return true;
        case VV_HOME: move(ui, s, high, t->min); return true;
        case VV_END: move(ui, s, high, t->max); return true;
        case VV_SPACE: case VV_ENTER:
            if (!t->pair) return false;
            g->high = !high;
            vivid_focus_key(ui, vv_slider_end(s, g->high));
            return true;
        default: return false;
    }
}

bool vv_slider_event(Vivid *ui, const VividEvent *e, void *context) {
    const VvSlider *s = context;
    Grab *g = grab(ui, s);
    VividRect r;
    if (!g || !vivid_rect(ui, s->wire.key, &r)) return false;
    switch (e->kind) {
        case VV_POINTER_DOWN:
            if (e->button != VV_PRIMARY) return false;
            down(ui, s, g, r, e->x);
            return true;
        case VV_DRAG: drag(ui, s, g, r, e->x); return true;
        case VV_POINTER_UP: {
            if (e->button != VV_PRIMARY) return false;
            const double raw = vv_slider_value(&s->track, r, e->x);
            if (g->part == BOTH && !g->moved) {
                g->high = nearest(&s->track, raw);
                move(ui, s, g->high, raw);
                vv_focus(ui, vv_lookup(ui, vv_slider_end(s, g->high)), false);
            }
            g->part = NOTHING;
            return true;
        }
        case VV_KEY_DOWN: return keys(ui, s, g, e);
        case VV_FOCUS:
            if (s->track.pair && e->value > 0) g->high = e->target == vv_slider_end(s, true);
            return false;
        default: return false;
    }
}
