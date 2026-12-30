#include "input.h"

typedef struct { double seen; bool begun; float wheel; } Kept;
typedef struct {
    VvWire wire;
    VividEditor *editor;
    double value, low, high, step;
    int places;
    bool padded, whole, optional, readonly;
} Number;

static double limit(const Number *n, double v) { return fmin(fmax(v, n->low), n->high); }

static double rounded(const Number *n, double v) {
    char text[VV_DECIMAL];
    if (n->places < 0) return v;
    vv_decimal_text(text, v, n->places, false);
    return vv_decimal(text, &v) ? v : 0;
}

static void write(const Number *n, char text[VV_DECIMAL], double v) {
    vv_decimal_text(text, v, n->places, n->padded);
}

static bool send(Vivid *ui, Number *n, VividEventKind kind, double v) {
    char text[VV_DECIMAL];
    write(n, text, v);
    n->value = v;
    return vv_send(ui, &n->wire, (VividEvent){.kind = kind, .text = text, .value = (float)v, .data = &v});
}

static void show(const Number *n, double v) {
    char text[VV_DECIMAL];
    write(n, text, v);
    if (strcmp(text, vivid_editor_text(n->editor)))
        vivid_editor_replace(n->editor, 0, vivid_editor_length(n->editor), text);
}

static void commit(Vivid *ui, Number *n) {
    double v;
    const char *text = vivid_editor_text(n->editor);
    if (n->readonly) return;
    if (!vv_decimal(text, &v)) v = n->optional && !*text ? NAN : n->value;
    else v = limit(n, rounded(n, v));
    if (!vv_decimal_same(v, n->value)) send(ui, n, VV_CHANGE, v);
    show(n, v);
    ui->dirty = true;
}

static bool nudge(Vivid *ui, Number *n, double steps) {
    char from[VV_DECIMAL], by[VV_DECIMAL], text[VV_DECIMAL];
    double v;
    if (n->readonly) return true;
    if (!vv_decimal(vivid_editor_text(n->editor), &v)) v = isnan(n->value) ? 0 : n->value;
    /* Tenths don't add up exactly, so the sum keeps only the digits of its parts. */
    vv_decimal_text(from, v, -1, false);
    vv_decimal_text(by, n->step, -1, false);
    const int a = vv_decimal_places(from), b = vv_decimal_places(by);
    v += steps * n->step;
    if (!strchr(from, 'e') && !strchr(by, 'e')) {
        vv_decimal_text(text, v, a > b ? a : b, false);
        vv_decimal(text, &v);
    }
    v = limit(n, rounded(n, v));
    if (!isfinite(v)) return true;
    if (!vv_decimal_same(v, n->value)) send(ui, n, VV_CHANGE, v);
    show(n, v);
    ui->dirty = true;
    return true;
}

static bool first(Vivid *ui, const VividEvent *e, void *context) {
    Number *n = context;
    double v;
    if (e->kind == VV_FOCUS && e->value <= 0) commit(ui, n);
    if (e->kind == VV_SUBMIT) {
        commit(ui, n);
        return send(ui, n, VV_SUBMIT, n->value);
    }
    if (e->kind == VV_CHANGE) {
        if (!vv_decimal(e->text, &v)) {
            if (n->optional && !*e->text && !isnan(n->value)) send(ui, n, VV_CHANGE, NAN);
        }
        else if (v = rounded(n, v), v >= n->low && v <= n->high && !vv_decimal_same(v, n->value))
            send(ui, n, VV_CHANGE, v);
        return true;
    }
    if (e->kind != VV_KEY_DOWN || (e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER))) return false;
    const double by = e->modifiers & VV_SHIFT ? 10 : 1;
    switch (e->keyboard) {
        case VV_UP: return nudge(ui, n, by);
        case VV_DOWN: return nudge(ui, n, -by);
        case VV_PAGE_UP: return nudge(ui, n, 10);
        case VV_PAGE_DOWN: return nudge(ui, n, -10);
        default: return false;
    }
}

static bool digit(char c) { return c >= '0' && c <= '9'; }

static bool exponent(const char *text, const char *p) {
    const char *next = p + (p[1] == '-' || p[1] == '+');
    return (*p == 'e' || *p == 'E') && p > text && digit(p[-1]) && digit(next[1]);
}

static const char *filter(Vivid *ui, VividEditor *editor, const char *text, bool pasted, void *context) {
    const Number *n = context;
    const char *point = strrchr(text, '.'), *comma = strrchr(text, ',');
    const bool later = comma && (!point || comma > point), points = point && strchr(text, '.') != point;
    const bool commas = comma &&
        (!later || strchr(text, ',') != comma || (!point && strspn(comma + 1, "0123456789") == 3));
    char *out = vivid_copy(ui, text, strlen(text) + 1), *to = out;
    if (!out) return NULL;
    for (const char *p = text; *p; ++p) {
        char c = *p;
        if (pasted && ((c == ',' && commas) || (c == '.' && (points || later)))) continue;
        if (c == ',') c = '.';
        const bool part = c == '.' || (pasted ? exponent(text, p) : c == 'e' || c == 'E');
        if (digit(c) || (c == '-' && (n->low < 0 || !n->whole)) || (part && (pasted || !n->whole))) *to++ = c;
    }
    *to = 0;
    if (pasted || n->places < 0) return out;
    const VividRange r = vivid_editor_selection(editor);
    const char *all = vivid_editor_text(editor), *at = strchr(all, '.');
    const bool full = at && r.anchor == r.head && r.head > (size_t)(at - all) &&
        vv_decimal_places(all) >= n->places;
    return full && digit(*out) ? NULL : out;
}

static bool wheel(Vivid *ui, const VividEvent *e, void *context) {
    enum { NOTCH = 16 };
    Number *n = context;
    if (e->kind != VV_WHEEL) return vv_box_press(ui, e, n->wire.key);
    Kept *k = vivid_state(ui, vivid_subkey(n->wire.key, "number"), sizeof(*k), NULL);
    if (!k || !vivid_key_focused(ui, n->wire.key) || e->dy == 0) return false;
    k->wheel += e->dy;
    const float steps = truncf(vv_clamp(k->wheel / NOTCH, -10, 10));
    k->wheel = steps != 0 ? 0 : k->wheel;
    return steps == 0 || nudge(ui, n, -steps);
}

static bool stepper(Vivid *ui, const VividEvent *e, void *context) {
    return e->kind == VV_PRESS && nudge(ui, context, e->index > 0 ? 1 : -1);
}

static void steppers(Vivid *ui, VividId frame, Number *n, float height, float glyph, bool faded) {
    const VividKey key = n->wire.key;
    const VividId column = VV_NODE(ui, frame, .width = 24, .height = VV_FILL, .rigid = true, .borders = {0, 0,
        0, 1}, .outline = vivid_theme(ui)->border);
    for (int up = 1; up >= 0; --up) {
        const bool end = !faded && !isnan(n->value) && (up ? n->value >= n->high : n->value <= n->low);
        vv_tool(ui, column, vivid_subkey(key, up ? "more" : "less"), (VvTool){
            .icon = up ? "chevron-up" : "chevron-down", .label = up ? "Increase" : "Decrease", .side = 23,
                .height = height / 2 - 1, .glyph = glyph, .disabled = faded || end, .faded = end,
                .plain = true, .index = up ? 1 : -1}, stepper, n);
    }
}

VividId vivid_numberinput(Vivid *ui, VividId parent, VividNumberInput p) {
    const VividTheme *t = vivid_theme(ui);
    const VvMetrics m = vv_metrics(p.size);
    const float pad = m.pad - 6;
    const bool bounded = p.min != 0 || p.max != 0;
    const Number made = {
        .wire = VV_WIRE(VV_KEYED(ui, parent, p, p.label), p), .low = bounded &&
        !isnan(p.min) ? p.min : -INFINITY, .high = bounded && !isnan(p.max) &&
        p.max >= p.min ? p.max : INFINITY, .step = isfinite(p.step) && p.step > 0 ? p.step : 1,
        .places = p.whole ? 0 : p.precision > VV_PLACES ? VV_PLACES : p.precision ? (int)p.precision : -1,
        .padded = p.padded && p.precision, .whole = p.whole, .optional = p.optional, .readonly = p.readonly,
    };
    Number *n = vivid_copy(ui, &made, sizeof(made));
    Kept *k = vivid_state(ui, vivid_subkey(made.wire.key, "number"), sizeof(*k), NULL);
    if (!n || !k) return VV_NONE;
    n->value = isfinite(p.value) ? limit(n, p.value) : NAN;
    VividNode box = {.fade = p.disabled ? 0.4f : 0, .disabled = p.disabled};
    VV_PLACE_INPUT(box, p);
    const VividId inner = vv_field(ui, parent, box, VV_FIELD_OF(p));
    VividNode f = vv_box_frame(ui, n->wire.key, p.error, p.disabled, p.size, p.radius);
    f.handler = wheel;
    f.context = n;
    const VividId frame = vivid_node(ui, inner, f);
    if (p.icon) {
        const VividId slot = VV_NODE(ui, frame, .pad = {0, 0, 0, pad}, .rigid = true);
        vv_icon(ui, slot, p.icon, m.text + 2, t->dimmed);
    }
    n->editor = vv_box(ui, frame, &n->wire, (VvBox){.filter = filter, .first = first, .context = n, .entry = {
        .label = VV_NAME(p), .placeholder = p.placeholder, .text = m.text, .pad = p.icon ? 8 : pad,
        .options = {.readonly = p.readonly, .limit = 64}, .autofocus = p.autofocus}});
    if (!n->editor) return inner;
    double typed;
    const bool same = vv_decimal(vivid_editor_text(n->editor), &typed) && vv_decimal_same(typed, n->value);
    if (!k->begun || !vv_box_focused(ui, n->wire.key) || (!vv_decimal_same(k->seen, n->value) && !same)) {
        char text[VV_DECIMAL];
        write(n, text, n->value);
        if (strcmp(text, vivid_editor_text(n->editor))) vivid_editor_set(n->editor, text);
    }
    k->begun = true;
    k->seen = n->value;
    if (!p.no_steppers) steppers(ui, frame, n, m.height, m.text - 2, p.disabled || p.readonly);
    return inner;
}
