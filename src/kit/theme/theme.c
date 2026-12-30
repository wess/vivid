#include "theme.h"

VividColor vv_theme_quiet(const VividTheme *t) {
    const VividColor tint = vv_soft(t, t->primary);
    const VividColor grounds[] = {t->body, t->surface, t->hover,
        vivid_mix(t->surface, vivid_alpha(tint, 1), tint.a),
        vivid_mix(t->surface, t->text, t->dark ? 0.04f : 0.07f)};
    return vv_legible(t->dark ? t->palette[VV_HUE_DARK][2] : t->palette[VV_HUE_GRAY][6], grounds, 5);
}

void vv_theme_derive(VividTheme *t) {
    const bool dark = t->dark;
    const VividColor white = {1, 1, 1, 1};
    VividColor (*p)[10] = t->palette;
    t->primary = p[t->hue][t->shade];
    t->body = dark ? p[VV_HUE_DARK][7] : white;
    t->surface = dark ? p[VV_HUE_DARK][6] : white;
    t->hover = dark ? p[VV_HUE_DARK][5] : p[VV_HUE_GRAY][0];
    t->text = dark ? p[VV_HUE_DARK][0] : p[VV_HUE_DARK][9];
    t->dimmed = vv_theme_quiet(t);
    t->border = dark ? p[VV_HUE_DARK][4] : p[VV_HUE_GRAY][3];
    t->selection = vivid_alpha(t->primary, 0.3f);
    t->success = p[VV_HUE_GREEN][t->shade];
    t->warning = p[VV_HUE_YELLOW][t->shade];
    t->danger = p[VV_HUE_RED][t->shade];
    t->info = p[VV_HUE_CYAN][t->shade];
}

static VividTheme base(bool dark) {
    VividTheme t = {.dark = dark, .hue = VV_HUE_BLUE, .shade = dark ? 8 : 6,
        .spacing = {10, 12, 16, 20, 32}, .radius = {2, 4, 8, 16, 32}, .text_size = {12, 14, 16, 18, 20},
        .corners = VV_SM, .line_height = 1.55f};
    snprintf(t.id, sizeof(t.id), "%s", dark ? "dark" : "light");
    snprintf(t.name, sizeof(t.name), "%s", dark ? "Dark" : "Light");
    for (unsigned hue = 0; hue < VV_HUES; ++hue)
        for (unsigned step = 0; step < 10; ++step)
            t.palette[hue][step] = vivid_color(vv_palette[hue][step], 1);
    vv_theme_derive(&t);
    return t;
}

VividTheme vivid_theme_light(void) { return base(false); }
VividTheme vivid_theme_dark(void) { return base(true); }

static VvThemes *themes(const Vivid *ui) {
    VvHub *hub = ui->hub;
    if (hub->themes) return hub->themes;
    VvThemes *made = malloc(sizeof(*made));
    if (!made) return NULL;
    *made = (VvThemes){.sides = {base(false), base(true)}};
    return hub->themes = made;
}

const VividTheme *vivid_theme(const Vivid *ui) {
    if (ui && ui->theme) return ui->theme;
    static VividTheme spare;
    const VvThemes *t = ui ? themes(ui) : NULL;
    if (!t) {
        if (!spare.shade) spare = base(true);
        return &spare;
    }
    return &t->sides[t->scheme == VV_SCHEME_SYSTEM ? ui->hub->dark : t->scheme == VV_SCHEME_DARK];
}

bool vivid_theme_use(Vivid *ui, const VividTheme *light, const VividTheme *dark) {
    VvThemes *t = ui ? themes(ui) : NULL;
    if (!t) return false;
    if (light) t->sides[0] = *light;
    if (dark) t->sides[1] = *dark;
    vv_dirty_all(ui->hub);
    return true;
}

void vivid_theme_scheme(Vivid *ui, VividScheme scheme) {
    VvThemes *t = ui ? themes(ui) : NULL;
    if (!t || t->scheme == scheme) return;
    t->scheme = scheme;
    vv_dirty_all(ui->hub);
}

VividScheme vivid_theme_choice(const Vivid *ui) {
    const VvThemes *t = ui ? themes(ui) : NULL;
    return t ? t->scheme : VV_SCHEME_SYSTEM;
}
