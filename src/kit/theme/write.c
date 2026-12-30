#include "theme.h"

static void key(VvJsonOut *o, const char *name) {
    vv_json_put(o, o->used > 1 ? ",\n  " : "\n  ");
    vv_json_quote(o, name, strlen(name));
    vv_json_put(o, ": ");
}

static void text(VvJsonOut *o, const char *name, const char *value) {
    key(o, name);
    vv_json_quote(o, value, strlen(value));
}

static void color(VvJsonOut *o, VividColor c) {
    char hex[12];
    const float parts[] = {c.r, c.g, c.b, c.a};
    unsigned v[4];
    for (unsigned i = 0; i < 4; ++i) v[i] = (unsigned)lroundf(vv_clamp(parts[i], 0, 1) * 255);
    snprintf(hex, sizeof(hex), v[3] < 255 ? "#%02x%02x%02x%02x" : "#%02x%02x%02x", v[0], v[1], v[2], v[3]);
    vv_json_quote(o, hex, strlen(hex));
}

static void steps(VvJsonOut *o, const char *name, const float *values, const float *usual) {
    if (!memcmp(values, usual, 5 * sizeof(*values))) return;
    key(o, name);
    for (unsigned i = 0; i < 5; ++i) {
        vv_json_put(o, i ? ", " : "[");
        vv_json_put_number(o, values[i]);
    }
    vv_json_put(o, "]");
}

static void palette(VvJsonOut *o, const VividTheme *t, const VividTheme *usual) {
    bool any = false;
    for (unsigned hue = 0; hue < VV_HUES; ++hue) {
        if (!memcmp(t->palette[hue], usual->palette[hue], sizeof(t->palette[hue]))) continue;
        if (!any) { key(o, "palette"); vv_json_put(o, "{\n    "); }
        else vv_json_put(o, ",\n    ");
        any = true;
        vv_json_quote(o, vv_hue_names[hue], strlen(vv_hue_names[hue]));
        for (unsigned i = 0; i < 10; ++i) { vv_json_put(o, i ? ", " : ": ["); color(o, t->palette[hue][i]); }
        vv_json_put(o, "]");
    }
    if (any) vv_json_put(o, "\n  }");
}

size_t vivid_theme_write(const VividTheme *theme, char *out, size_t room) {
    if (out && room) *out = 0;
    if (!theme) return 0;
    VividTheme t = *theme;
    const VividTheme usual = t.dark ? vivid_theme_dark() : vivid_theme_light();
    const VividColor tint = vivid_alpha(t.primary, 0.3f);
    VvJsonOut o = {.out = out, .room = room};
    vv_json_put(&o, "{");
    text(&o, "name", t.name);
    text(&o, "id", t.id);
    text(&o, "scheme", t.dark ? "dark" : "light");
    for (unsigned i = 0; i < VV_THEME_COLORS; ++i) {
        const VividColor c = *vv_theme_color(&t, i);
        if (vv_theme_colors[i].offset == offsetof(VividTheme, selection) && !memcmp(&c, &tint, sizeof(c)))
            continue;
        key(&o, vv_theme_colors[i].name);
        color(&o, c);
    }
    if (*t.font) text(&o, "fontfamily", t.font);
    if (*t.mono) text(&o, "monofamily", t.mono);
    if (t.corners >= VV_XS && t.corners <= VV_SCALE_FULL) text(&o, "radius", vv_scale_names[t.corners]);
    if (t.hue != usual.hue && (unsigned)t.hue < VV_HUES) text(&o, "hue", vv_hue_names[t.hue]);
    if (t.shade != usual.shade) { key(&o, "shade"); vv_json_put_number(&o, t.shade); }
    if (t.line_height != usual.line_height) { key(&o, "lineheight"); vv_json_put_number(&o, t.line_height); }
    steps(&o, "spacing", t.spacing, usual.spacing);
    steps(&o, "radii", t.radius, usual.radius);
    steps(&o, "textsizes", t.text_size, usual.text_size);
    palette(&o, &t, &usual);
    vv_json_put(&o, "\n}\n");
    return o.used;
}
