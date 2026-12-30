#ifndef VV_KIT_THEME_H
#define VV_KIT_THEME_H

#include "../kit.h"
#include "../../core/json/json.h"

typedef struct { const char *name; size_t offset; } VvThemeColor;
enum { VV_THEME_COLORS = 12 };
extern const VvThemeColor vv_theme_colors[VV_THEME_COLORS];
static inline VividColor *vv_theme_color(VividTheme *t, unsigned i) {
    return (VividColor *)(void *)((char *)t + vv_theme_colors[i].offset);
}

extern const char *const vv_hue_names[VV_HUES];
extern const char *const vv_scale_names[VV_SCALE_FULL + 1];
VividColor vv_theme_quiet(const VividTheme *theme);
void vv_theme_derive(VividTheme *theme);

void vv_title_case(const char *id, char *out, size_t room);
bool vv_theme_read(const char *json, size_t bytes, VividTheme *theme, char *error, size_t room);

/* The caller frees each and the list. */
char **vv_list_files(const char *folder, const char *ending, size_t *count);
enum { VV_THEME_BYTES = 1024 * 1024 };

struct VividThemes {
    struct { VividTheme theme; VividThemeSource source; char *path; } *items;
    size_t count, capacity;
    char light[48], dark[48], choice[56];
    VividThemeChanged changed;
    void *context;
};
bool vv_themes_put(VividThemes *themes, const VividTheme *theme, VividThemeSource source, const char *path);

#endif
