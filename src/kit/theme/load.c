#include "theme.h"

static void lower(char *text) {
    for (; *text; ++text) if (*text >= 'A' && *text <= 'Z') *text = (char)(*text + 32);
}

static bool named(VividTheme *theme, const char *id) {
    if (strlen(id) >= sizeof(theme->id)) return false;
    snprintf(theme->id, sizeof(theme->id), "%s", id);
    if (!*theme->name) vv_title_case(theme->id, theme->name, sizeof(theme->name));
    lower(theme->id);
    return true;
}

bool vivid_themes_json(VividThemes *t, const char *id, const char *json, size_t bytes,
                       char *error, size_t room) {
    VividTheme theme;
    if (!t || !(id && *id ? vv_theme_read(json, bytes, &theme, error, room) :
                            vivid_theme_json(json, bytes, &theme, error, room))) return false;
    const char *reason = id && *id && !named(&theme, id) ? "The id is too long." :
        !vv_themes_put(t, &theme, VV_THEME_CUSTOM, NULL) ? "The theme can't be kept." : NULL;
    if (reason && error && room) snprintf(error, room, "%s", reason);
    return !reason;
}

static bool load(VividThemes *t, const char *path, const char *name, char *error, size_t room) {
    VividTheme theme;
    char id[sizeof(theme.id)];
    const size_t n = strlen(name) - strlen(".json");
    if (n >= sizeof(id)) { snprintf(error, room, "The file name is too long."); return false; }
    memcpy(id, name, n);
    id[n] = 0;
    size_t bytes;
    char *json = vv_read_file(path, VV_THEME_BYTES, &bytes);
    if (!json) { snprintf(error, room, "The file can't be read or is larger than 1 MB."); return false; }
    const bool read = vv_theme_read(json, bytes, &theme, error, room);
    free(json);
    if (!read) return false;
    if (named(&theme, id) && vv_themes_put(t, &theme, VV_THEME_FILE, path)) return true;
    snprintf(error, room, "The theme can't be kept.");
    return false;
}

size_t vivid_themes_load(VividThemes *t, const char *folder, VividThemeFailed failed, void *context) {
    size_t count = 0, added = 0;
    if (!t || !folder || !*folder) return 0;
    char **names = vv_list_files(folder, ".json", &count);
    for (size_t i = 0; i < count; ++i) {
        const size_t room = strlen(folder) + strlen(names[i]) + 2;
        char *path = malloc(room), error[200] = "";
        if (path) {
            snprintf(path, room, "%s/%s", folder, names[i]);
            if (load(t, path, names[i], error, sizeof(error))) added++;
            else if (failed) failed(context, path, error);
        }
        free(path);
        free(names[i]);
    }
    free(names);
    return added;
}
