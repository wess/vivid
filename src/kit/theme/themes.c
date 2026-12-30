#include "theme.h"

static void copy(char *out, size_t room, const char *text) { snprintf(out, room, "%s", text); }

static size_t themes_index(const VividThemes *t, const char *id) {
    size_t i = 0;
    while (i < t->count && (!id || strcmp(t->items[i].theme.id, id))) i++;
    return i;
}

bool vv_themes_put(VividThemes *t, const VividTheme *theme, VividThemeSource source, const char *path) {
    if (!*theme->id) return false;
    const size_t i = themes_index(t, theme->id);
    if (i == t->capacity) {
        const size_t room = t->capacity ? t->capacity * 2 : 8;
        void *grown = realloc(t->items, room * sizeof(*t->items));
        if (!grown) return false;
        t->items = grown;
        t->capacity = room;
    }
    char *file = vv_strdup(path);
    if (path && !file) return false;
    if (i == t->count) t->count++;
    else free(t->items[i].path);
    t->items[i].theme = *theme;
    t->items[i].source = source;
    t->items[i].path = file;
    return true;
}

VividThemes *vivid_themes(bool presets) {
    static const char *const names[] = {"catppuccin", "nord", "tokyonight", "gruvbox",
        "dracula", "solarizedlight"};
    VividThemes *t = calloc(1, sizeof(*t));
    if (!t) return NULL;
    VividTheme theme = vivid_theme_light();
    bool ok = vv_themes_put(t, &theme, VV_THEME_BUILTIN, NULL);
    theme = vivid_theme_dark();
    ok = ok && vv_themes_put(t, &theme, VV_THEME_BUILTIN, NULL);
    for (size_t i = 0; ok && presets && i < sizeof(names) / sizeof(*names); ++i)
        ok = vivid_theme_preset(names[i], &theme) && vv_themes_put(t, &theme, VV_THEME_BUILTIN, NULL);
    if (!ok) { vivid_themes_free(t); return NULL; }
    copy(t->light, sizeof(t->light), "light");
    copy(t->dark, sizeof(t->dark), "dark");
    copy(t->choice, sizeof(t->choice), "system");
    return t;
}

void vivid_themes_free(VividThemes *t) {
    if (!t) return;
    for (size_t i = 0; i < t->count; ++i) free(t->items[i].path);
    free(t->items);
    free(t);
}

bool vivid_themes_add(VividThemes *t, const VividTheme *theme) {
    return t && theme && vv_themes_put(t, theme, VV_THEME_CUSTOM, NULL);
}

size_t vivid_themes_count(const VividThemes *t) { return t ? t->count : 0; }

const VividTheme *vivid_themes_at(const VividThemes *t, size_t i) {
    return t && i < t->count ? &t->items[i].theme : NULL;
}

const VividTheme *vivid_themes_find(const VividThemes *t, const char *id) {
    return t ? vivid_themes_at(t, themes_index(t, id)) : NULL;
}

VividThemeSource vivid_themes_source(const VividThemes *t, size_t i, const char **path) {
    const bool known = t && i < t->count;
    if (path) *path = known ? t->items[i].path : NULL;
    return known ? t->items[i].source : VV_THEME_BUILTIN;
}

bool vivid_themes_pair(VividThemes *t, const char *light, const char *dark) {
    if (!t || (light && !vivid_themes_find(t, light)) || (dark && !vivid_themes_find(t, dark))) return false;
    if (light) copy(t->light, sizeof(t->light), light);
    if (dark) copy(t->dark, sizeof(t->dark), dark);
    return true;
}

void vivid_themes_remember(VividThemes *t, VividThemeChanged changed, void *context) {
    if (!t) return;
    t->changed = changed;
    t->context = context;
}

const char *vivid_themes_choice(const VividThemes *t) { return t ? t->choice : "system"; }
