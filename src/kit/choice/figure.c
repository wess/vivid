#include "figure.h"

#include <math.h>
#include <stdint.h>

typedef struct { char *at; size_t room, used; } Out;

static void put(Out *o, const char *text, size_t bytes) {
    for (size_t i = 0; i < bytes && o->used + 1 < o->room; ++i) o->at[o->used++] = text[i];
}

static void words(Out *o, const char *text) { for (; text && *text; ++text) put(o, text, 1); }

static double power(unsigned n) { double p = 1; while (n--) p *= 10; return p; }

static void digits(Out *o, double value, VvFigure style) {
    unsigned places = style.decimals > 9 ? 9 : style.decimals;
    while (places && value * power(places) >= 1e15) places--;
    const uint64_t unit = (uint64_t)power(places), scaled = (uint64_t)(value * (double)unit + 0.5);
    char text[48];
    size_t from = sizeof(text);
    uint64_t rest = scaled % unit;
    bool shown = !style.trim;
    for (unsigned i = 0; i < places; ++i, rest /= 10) {
        shown |= rest % 10 != 0;
        if (shown) text[--from] = (char)('0' + rest % 10);
    }
    if (places && shown) text[--from] = '.';
    uint64_t whole = scaled / unit;
    for (unsigned i = 0; i == 0 || whole; ++i, whole /= 10) {
        if (style.group && i && i % 3 == 0) text[--from] = ',';
        text[--from] = (char)('0' + whole % 10);
    }
    put(o, text + from, sizeof(text) - from);
}

char *vv_figure(char *out, size_t room, double value, VvFigure style) {
    if (!out || !room) return out;
    Out o = {out, room, 0};
    const double size = fabs(value);
    int exponent = 0;
    if (isnan(value)) { put(&o, "\u2013", 3); out[o.used] = 0; return out; }
    if (value < 0 && size * power(style.decimals > 9 ? 9 : style.decimals) >= 0.5) put(&o, "-", 1);
    words(&o, style.prefix);
    if (isinf(value)) put(&o, "\u221e", 3);
    else if (size < 1e15) digits(&o, size, style);
    else {
        exponent = (int)floor(log10(size));
        double lead = size / pow(10, exponent);
        if (lead >= 9.995) { lead = 1; exponent++; }
        digits(&o, lead, (VvFigure){.decimals = 2, .trim = true});
        put(&o, "e", 1);
        digits(&o, exponent, (VvFigure){0});
    }
    words(&o, style.suffix);
    out[o.used] = 0;
    return out;
}

unsigned vv_figure_places(double step) {
    step = fabs(step);
    if (!isfinite(step)) return 0;
    for (unsigned n = 0; n < 9; ++n) {
        const double scaled = step * power(n);
        if (fabs(scaled - round(scaled)) < 1e-6 * fmax(1, scaled) && round(scaled) >= (step > 0)) return n;
    }
    return 9;
}
