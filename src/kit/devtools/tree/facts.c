#include "tree.h"

#include <stdarg.h>

static VvFact *next(VvFacts *f, const char *name) {
    if (f->count == sizeof(f->items) / sizeof(*f->items)) return NULL;
    VvFact *fact = &f->items[f->count++];
    snprintf(fact->name, sizeof(fact->name), "%s", name);
    return fact;
}

void vv_dev_fact(VvFacts *f, const char *name, const char *format, ...) {
    VvFact *fact = next(f, name);
    if (!fact) return;
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(fact->value, sizeof(fact->value), format, args);
    va_end(args);
    if (n < (int)sizeof(fact->value)) return;
    size_t end = sizeof(fact->value) - 4;
    while (end && ((unsigned char)fact->value[end] & 0xc0) == 0x80) end--;
    memset(fact->value + end, 0, sizeof(fact->value) - end);
    memcpy(fact->value + end, "\xe2\x80\xa6", 3);
}

const char *vv_dev_short(char out[VV_DECIMAL], double value) {
    vv_decimal_text(out, isfinite(value) ? value : 0, 2, false);
    return out;
}

void vv_dev_fact_number(VvFacts *f, const char *name, double value) {
    char text[VV_DECIMAL];
    if (value != 0) vv_dev_fact(f, name, "%s", vv_dev_short(text, value));
}

static unsigned byte(float v) { return (unsigned)(vv_clamp(v, 0, 1) * 255 + 0.5f); }

bool vv_dev_color(char out[10], VividColor c) {
    if (!(c.a > 0)) return false;
    if (byte(c.a) == 255) snprintf(out, 10, "#%02x%02x%02x", byte(c.r), byte(c.g), byte(c.b));
    else snprintf(out, 10, "#%02x%02x%02x%02x", byte(c.r), byte(c.g), byte(c.b), byte(c.a));
    return true;
}

void vv_dev_fact_color(VvFacts *f, const char *name, VividColor c) {
    char text[10];
    if (!vv_dev_color(text, c)) return;
    vv_dev_fact(f, name, "%s", text);
    if (f->count && !strcmp(f->items[f->count - 1].name, name)) {
        f->items[f->count - 1].color = c;
        f->items[f->count - 1].swatch = true;
    }
}

static const char *side(char out[VV_DECIMAL], float value) {
    if (value < VV_PUSH / 2) return vv_dev_short(out, value);
    memcpy(out, "push", 5);
    return out;
}

void vv_dev_fact_edges(VvFacts *f, const char *name, VividEdges e) {
    char a[VV_DECIMAL], b[VV_DECIMAL], c[VV_DECIMAL], d[VV_DECIMAL];
    if (!vv_dev_edged(e)) return;
    side(a, e.top); side(b, e.right); side(c, e.bottom); side(d, e.left);
    if (strcmp(a, c) || strcmp(b, d)) vv_dev_fact(f, name, "%s %s %s %s", a, b, c, d);
    else if (strcmp(a, b)) vv_dev_fact(f, name, "%s %s", a, b);
    else vv_dev_fact(f, name, "%s", a);
}
