#ifndef VIVID_KIT_THEME_H
#define VIVID_KIT_THEME_H

#include <vivid/app.h>

/* Steps of the spacing, radius, text and control sizes. Zero selects a component's default. */
typedef enum {
    VV_SCALE_AUTO, VV_XS, VV_SM, VV_MD, VV_LG, VV_XL,
    VV_SCALE_NONE, /* No spacing, or square corners. */
    VV_SCALE_FULL  /* Fully round corners. */
} VividScale;

/* How a control uses its color. Zero selects a component's default. */
typedef enum {
    VV_VARIANT_AUTO,
    VV_FILLED,
    VV_LIGHT,       /* A soft tint with colored text. */
    VV_OUTLINE,     /* A border with colored text. */
    VV_SUBTLE,      /* No fill until the pointer is over it. */
    VV_NEUTRAL,     /* The surface color with a border. */
    VV_TRANSPARENT,
    VV_WHITE
} VividVariant;

typedef enum {
    VV_HUE_DARK, VV_HUE_GRAY, VV_HUE_RED, VV_HUE_PINK, VV_HUE_GRAPE, VV_HUE_VIOLET, VV_HUE_INDIGO,
    VV_HUE_BLUE, VV_HUE_CYAN, VV_HUE_TEAL, VV_HUE_GREEN, VV_HUE_LIME, VV_HUE_YELLOW,
    VV_HUE_ORANGE, VV_HUES,
    VV_TONE_PRIMARY, VV_TONE_SUCCESS, VV_TONE_WARNING, VV_TONE_DANGER, VV_TONE_INFO,
    VV_TONE_TEXT, VV_TONE_DIMMED
} VividHue;

/* Component colors take these, which follow the theme, or any fixed color. */
#define VV_TONE(hue) ((VividColor){(float)(hue), 0, 0, -1})
#define VV_GRAY VV_TONE(VV_HUE_GRAY)
#define VV_RED VV_TONE(VV_HUE_RED)
#define VV_PINK VV_TONE(VV_HUE_PINK)
#define VV_GRAPE VV_TONE(VV_HUE_GRAPE)
#define VV_VIOLET VV_TONE(VV_HUE_VIOLET)
#define VV_INDIGO VV_TONE(VV_HUE_INDIGO)
#define VV_BLUE VV_TONE(VV_HUE_BLUE)
#define VV_CYAN VV_TONE(VV_HUE_CYAN)
#define VV_TEAL VV_TONE(VV_HUE_TEAL)
#define VV_GREEN VV_TONE(VV_HUE_GREEN)
#define VV_LIME VV_TONE(VV_HUE_LIME)
#define VV_YELLOW VV_TONE(VV_HUE_YELLOW)
#define VV_ORANGE VV_TONE(VV_HUE_ORANGE)
#define VV_ACCENT VV_TONE(VV_TONE_PRIMARY)
#define VV_SUCCESS VV_TONE(VV_TONE_SUCCESS)
#define VV_CAUTION VV_TONE(VV_TONE_WARNING)
#define VV_DANGER VV_TONE(VV_TONE_DANGER)
#define VV_NOTICE VV_TONE(VV_TONE_INFO)
#define VV_DIMMED VV_TONE(VV_TONE_DIMMED)

typedef struct {
    char id[48], name[64];
    bool dark;
    VividHue hue;    /* The palette family behind the primary color. */
    unsigned shade;  /* The step that filled controls use, from 0 to 9. */
    VividColor palette[VV_HUES][10];
    VividColor primary, body, surface, hover, text, dimmed, border, selection;
    VividColor success, warning, danger, info;
    float spacing[5], radius[5], text_size[5]; /* From VV_XS to VV_XL. */
    VividScale corners; /* The radius of components that don't set one. */
    float line_height;
    char font[64], mono[64]; /* Empty selects the system's fonts. */
} VividTheme;

VividTheme vivid_theme_light(void);
VividTheme vivid_theme_dark(void);
/* catppuccin, nord, tokyonight, gruvbox, dracula or solarizedlight. */
bool vivid_theme_preset(const char *name, VividTheme *theme);
/* On failure, theme keeps its value and error receives a message with the line and column. Every
   key is optional. See docs/themes.md. */
bool vivid_theme_json(const char *json, size_t bytes, VividTheme *theme, char *error, size_t room);
/* Returns the bytes that the whole text needs without its final zero, as snprintf does. */
size_t vivid_theme_write(const VividTheme *theme, char *out, size_t room);

const VividTheme *vivid_theme(const Vivid *ui);
/* The color of text under a node: that of the button around it, or the theme's. Label, Title, Icon
   and Loader use it when they have no color. */
VividColor vivid_text_color(const Vivid *ui, VividId parent);
/* Uses one theme in light mode and one in dark mode, in every window. NULL keeps that side. */
bool vivid_theme_use(Vivid *ui, const VividTheme *light, const VividTheme *dark);
typedef enum { VV_SCHEME_SYSTEM, VV_SCHEME_LIGHT, VV_SCHEME_DARK } VividScheme;
void vivid_theme_scheme(Vivid *ui, VividScheme scheme);
VividScheme vivid_theme_choice(const Vivid *ui);

/* Starts with Light and Dark. Adding a theme replaces the one with its id. Themes that the
   functions return stay valid until the next change. */
typedef struct VividThemes VividThemes;
typedef enum { VV_THEME_BUILTIN, VV_THEME_CUSTOM, VV_THEME_FILE } VividThemeSource;
VividThemes *vivid_themes(bool presets); /* With the named presets, if presets is true. */
void vivid_themes_free(VividThemes *themes);
bool vivid_themes_add(VividThemes *themes, const VividTheme *theme);
/* Adds a theme from JSON. An id takes the place of the one in the text. */
bool vivid_themes_json(VividThemes *themes, const char *id, const char *json, size_t bytes, char *error, size_t room);
/* Adds every .json file of a folder, with the file's name as its id, and returns how many. Failed
   receives each file that can't be used. */
typedef void (*VividThemeFailed)(void *context, const char *path, const char *error);
size_t vivid_themes_load(VividThemes *themes, const char *folder, VividThemeFailed failed, void *context);
size_t vivid_themes_count(const VividThemes *themes);
const VividTheme *vivid_themes_at(const VividThemes *themes, size_t i);
const VividTheme *vivid_themes_find(const VividThemes *themes, const char *id);
/* Where a theme came from. Path is its file, or NULL. */
VividThemeSource vivid_themes_source(const VividThemes *themes, size_t i, const char **path);
/* The two themes that follow the system. NULL keeps that side. */
bool vivid_themes_pair(VividThemes *themes, const char *light, const char *dark);
/* Applies "system", "theme:nord" or a plain id in every window. An unknown id keeps the current
   choice, applies that, and returns false. */
bool vivid_themes_choose(Vivid *ui, VividThemes *themes, const char *choice);
/* "system" or "theme:" and an id, for the application's saved settings. */
const char *vivid_themes_choice(const VividThemes *themes);
/* Goes to the light theme of the pair from a dark theme, and to the dark one from a light one. */
void vivid_themes_toggle(Vivid *ui, VividThemes *themes);
/* Calls changed after each new choice, to save it. */
typedef void (*VividThemeChanged)(void *context, const char *choice);
void vivid_themes_remember(VividThemes *themes, VividThemeChanged changed, void *context);

/* A theme for the components inside the block. It colors no background, and dialogs and toasts keep
   the application's theme. Don't leave the block with break, return or goto. */
#define Themed(theme) \
    for (const VividTheme *vv_outer = vivid_theme_begin(ui, (theme)), *vv_themed = vivid_theme(ui); \
         vv_themed; vv_themed = NULL, vivid_theme_end(ui, vv_outer)) switch (0) default:
/* The same as calls. Vivid copies the theme. End takes what begin returned. */
const VividTheme *vivid_theme_begin(Vivid *ui, const VividTheme *theme);
void vivid_theme_end(Vivid *ui, const VividTheme *outer);
/* A theme whose text, spacing and round corners are larger or smaller. */
VividTheme vivid_theme_scaled(const VividTheme *theme, float factor);

/* Resolves VV_BLUE, VV_DANGER and the like. Fixed colors come back unchanged. */
VividColor vivid_tone(const Vivid *ui, VividColor color);
/* For components of your own that match the kit's. An unset color is the primary one, and no
   variant is VV_FILLED. The ink can be read on both fills. */
typedef struct { VividColor fill, hover, ink, border; } VividVariantColors;
VividVariantColors vivid_variant(const Vivid *ui, VividVariant variant, VividColor color);
/* One step of a palette family, from 0, the lightest, to 9. */
VividColor vivid_shade(const Vivid *ui, VividHue hue, unsigned step);

#endif
