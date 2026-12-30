#include "theme.h"

/* Unknown and repeated keys are errors, because they are nearly always mistakes. */
typedef enum {
    IGNORED = VV_THEME_COLORS, NAME, ID, SCHEME, FONT, MONO, RADIUS, HUE, SHADE, LINE, SPACING,
    RADII, SIZES, PALETTE, SLOTS
} Slot;
static const char *const others[SLOTS - IGNORED] = {
    "$schema", "name", "id", "scheme", "fontfamily", "monofamily", "radius", "hue", "shade",
    "lineheight", "spacing",
    "radii", "textsizes", "palette",
};

static bool bad(VvJson *j, const char *what) {
    char text[44];
    if (vv_json_text(j, text, sizeof(text)) >= sizeof(text))
        return vv_json_fail(j, "%s \"%s...\"", what, text);
    return vv_json_fail(j, "%s \"%s\"", what, text);
}

static bool string(VvJson *j) {
    return vv_json_next(j) == VV_JSON_STRING || vv_json_fail(j, "Expected a string");
}

static bool words(VvJson *j, char *out, size_t room) {
    if (!string(j)) return false;
    const size_t n = vv_json_text(j, out, room);
    if (n >= room) return vv_json_fail(j, "Use at most %zu bytes here", room - 1);
    for (size_t i = 0; i < n; ++i)
        if ((unsigned char)out[i] < ' ' || out[i] == 127)
            return vv_json_fail(j, "Control characters aren't allowed here");
    return true;
}

static bool color(VvJson *j, VividColor *out) {
    char text[64];
    if (!string(j)) return false;
    const size_t n = vv_json_text(j, text, sizeof(text));
    return (n < sizeof(text) && strlen(text) == n && vivid_css(text, out)) || bad(j, "Unknown color");
}

static bool choice(VvJson *j, const char *const *names, unsigned count, unsigned *out) {
    if (!string(j)) return false;
    for (unsigned i = 0; i < count; ++i) if (*names[i] && vv_json_is(j, names[i])) { *out = i; return true; }
    return bad(j, "Unknown value");
}

static bool number(VvJson *j, float low, float high, float *out) {
    if (vv_json_next(j) != VV_JSON_NUMBER) return vv_json_fail(j, "Expected a number");
    if (!(j->number >= low && j->number <= high))
        return vv_json_fail(j, "Use a number from %d to %d", (int)ceilf(low), (int)high);
    *out = (float)j->number;
    return true;
}

static bool opens(VvJson *j, VvJsonKind kind) {
    return vv_json_next(j) == kind ||
        vv_json_fail(j, kind == VV_JSON_ARRAY ? "Expected an array" : "Expected an object");
}

static bool closes(VvJson *j, unsigned count) {
    return vv_json_next(j) == VV_JSON_CLOSE || vv_json_fail(j, "Expected %u values", count);
}

static bool steps(VvJson *j, float low, float high, float out[5]) {
    if (!opens(j, VV_JSON_ARRAY)) return false;
    for (unsigned i = 0; i < 5; ++i) if (!number(j, low, high, &out[i])) return false;
    return closes(j, 5);
}

static bool palette(VvJson *j, VividTheme *t) {
    unsigned seen = 0;
    if (!opens(j, VV_JSON_OBJECT)) return false;
    while (vv_json_next(j) == VV_JSON_KEY) {
        unsigned hue = 0;
        while (hue < VV_HUES && !vv_json_is(j, vv_hue_names[hue])) hue++;
        if (hue == VV_HUES) return bad(j, "Unknown palette color");
        if (seen >> hue & 1) return bad(j, "Repeated key");
        seen |= 1u << hue;
        if (!opens(j, VV_JSON_ARRAY)) return false;
        for (unsigned i = 0; i < 10; ++i) if (!color(j, &t->palette[hue][i])) return false;
        if (!closes(j, 10)) return false;
    }
    return j->kind == VV_JSON_CLOSE;
}

static bool slot(VvJson *j, unsigned which, VividTheme *t) {
    static const char *const schemes[] = {"light", "dark"};
    char skipped[256];
    unsigned at = 0;
    float shade = 0;
    if (which < VV_THEME_COLORS) return color(j, vv_theme_color(t, which));
    switch ((Slot)which) {
        case IGNORED: return words(j, skipped, sizeof(skipped));
        case NAME: return words(j, t->name, sizeof(t->name));
        case ID: return words(j, t->id, sizeof(t->id));
        case SCHEME: return choice(j, schemes, 2, &at);
        case FONT: return words(j, t->font, sizeof(t->font));
        case MONO: return words(j, t->mono, sizeof(t->mono));
        case RADIUS:
            if (!choice(j, vv_scale_names, VV_SCALE_FULL + 1, &at)) return false;
            t->corners = (VividScale)at;
            return true;
        case HUE:
            if (!choice(j, vv_hue_names, VV_HUES, &at)) return false;
            t->hue = (VividHue)at;
            return true;
        case SHADE:
            if (!number(j, 0, 9, &shade)) return false;
            if (shade != floorf(shade)) return vv_json_fail(j, "Expected a whole number");
            t->shade = (unsigned)shade;
            return true;
        case LINE: return number(j, 1, 4, &t->line_height);
        case SPACING: return steps(j, 0, 256, t->spacing);
        case RADII: return steps(j, 0, 256, t->radius);
        case SIZES: return steps(j, 4, 128, t->text_size);
        default: return palette(j, t);
    }
}

static bool scheme(const char *json, size_t bytes, bool *dark) {
    VvJson j;
    *dark = true;
    vv_json_open(&j, json, bytes);
    if (vv_json_next(&j) != VV_JSON_OBJECT) return false;
    while (vv_json_next(&j) == VV_JSON_KEY) {
        if (!vv_json_is(&j, "scheme")) vv_json_skip(&j);
        else if (vv_json_next(&j) == VV_JSON_STRING) *dark = !vv_json_is(&j, "light");
    }
    return j.kind == VV_JSON_CLOSE;
}

static bool read(VvJson *j, VividTheme *t) {
    uint32_t seen = 0;
    if (vv_json_next(j) != VV_JSON_OBJECT) return vv_json_fail(j, "Expected an object");
    while (vv_json_next(j) == VV_JSON_KEY) {
        unsigned i = 0;
        while (i < SLOTS && !vv_json_is(j, i < IGNORED ? vv_theme_colors[i].name : others[i - IGNORED])) i++;
        if (i == SLOTS) return bad(j, "Unknown key");
        if (seen >> i & 1) return bad(j, "Repeated key");
        seen |= UINT32_C(1) << i;
        if (!slot(j, i, t)) return false;
    }
    if (j->kind != VV_JSON_CLOSE || vv_json_next(j) != VV_JSON_END) return false;
    VividTheme rest = *t;
    vv_theme_derive(&rest);
    for (unsigned i = 0; i < VV_THEME_COLORS; ++i)
        if (!(seen >> i & 1)) *vv_theme_color(t, i) = *vv_theme_color(&rest, i);
    if (!(seen >> 5 & 1)) t->dimmed = vv_theme_quiet(t);
    if (!(seen >> 7 & 1)) t->selection = vivid_alpha(t->primary, 0.3f);
    return true;
}

static void identify(VividTheme *t) {
    size_t used = 0;
    for (const char *s = t->name; *s && used + 1 < sizeof(t->id); ++s) {
        const char c = *s >= 'A' && *s <= 'Z' ? (char)(*s + 32) : *s;
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) t->id[used++] = c;
    }
    t->id[used] = 0;
    if (!used) snprintf(t->id, sizeof(t->id), "custom");
}

bool vv_theme_read(const char *json, size_t bytes, VividTheme *theme, char *error, size_t room) {
    VvJson j;
    bool dark = true;
    if (error && room) *error = 0;
    if (!json || bytes > VV_THEME_BYTES) {
        if (error && room)
            snprintf(error, room, "%s", json ? "The theme is larger than 1 MB." : "There is no theme.");
        return false;
    }
    scheme(json, bytes, &dark);
    VividTheme t = dark ? vivid_theme_dark() : vivid_theme_light();
    *t.name = *t.id = 0;
    vv_json_open(&j, json, bytes);
    if (!read(&j, &t)) { vv_json_explain(&j, error, room); return false; }
    *theme = t;
    return true;
}

bool vivid_theme_json(const char *json, size_t bytes, VividTheme *theme, char *error, size_t room) {
    VividTheme t;
    if (!theme || !vv_theme_read(json, bytes, &t, error, room)) return false;
    if (!*t.id) identify(&t);
    if (!*t.name) vv_title_case(t.id, t.name, sizeof(t.name));
    *theme = t;
    return true;
}
