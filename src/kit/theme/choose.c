#include "theme.h"

static void apply(Vivid *ui, const VividThemes *t) {
    const VividTheme *fixed = strncmp(t->choice, "theme:", 6) ? NULL : vivid_themes_find(t, t->choice + 6);
    if (fixed) vivid_theme_use(ui, fixed->dark ? NULL : fixed, fixed->dark ? fixed : NULL);
    else vivid_theme_use(ui, vivid_themes_find(t, t->light), vivid_themes_find(t, t->dark));
    vivid_theme_scheme(ui, !fixed ? VV_SCHEME_SYSTEM : fixed->dark ? VV_SCHEME_DARK : VV_SCHEME_LIGHT);
}

static bool named(const char *choice, char *id, size_t room) {
    *id = 0;
    if (!choice) return true;
    while (*choice == ' ' || (*choice >= 9 && *choice <= 13)) choice++;
    size_t n = strlen(choice);
    while (n && (choice[n - 1] == ' ' || (choice[n - 1] >= 9 && choice[n - 1] <= 13))) n--;
    if (n > 6 && !strncmp(choice, "theme:", 6)) { choice += 6; n -= 6; }
    else if (!n || (n == 6 && !strncmp(choice, "system", 6)) || (n == 4 && !strncmp(choice, "auto", 4)))
        return true;
    if (n >= room) return false;
    memcpy(id, choice, n);
    id[n] = 0;
    return true;
}

bool vivid_themes_choose(Vivid *ui, VividThemes *t, const char *choice) {
    char id[sizeof(t->light)], next[sizeof(t->choice)];
    if (!ui || !t) return false;
    if (!named(choice, id, sizeof(id)) || (*id && !vivid_themes_find(t, id))) { apply(ui, t); return false; }
    snprintf(next, sizeof(next), "%s%s", *id ? "theme:" : "system", id);
    const bool changed = strcmp(next, t->choice) != 0;
    memcpy(t->choice, next, sizeof(next));
    apply(ui, t);
    if (changed && t->changed) t->changed(t->context, t->choice);
    return true;
}

void vivid_themes_toggle(Vivid *ui, VividThemes *t) {
    if (ui && t) vivid_themes_choose(ui, t, vivid_theme(ui)->dark ? t->light : t->dark);
}
