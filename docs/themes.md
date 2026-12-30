# Themes

The kit draws every component with the colors, sizes and fonts of a theme. There is one theme for light mode and one for dark mode, and Vivid follows the system between them. A change applies to every window at once.

## Pick a scheme

`vivid_theme_scheme(ui, scheme)` takes `VV_SCHEME_SYSTEM`, `VV_SCHEME_LIGHT` or `VV_SCHEME_DARK`. The system's choice is the default. Read the theme in use with `vivid_theme(ui)`, and take your own colors and sizes from it so that they change along.

```c
const VividTheme *theme = vivid_theme(ui);
Column(.padding = 16, .gap = theme->spacing[1], .radius = theme->radius[1],
       .fill = theme->surface, .border = 1, .outline = theme->border) {
    Label("Storage");
    Label("12 GB free", .size = VV_SM, .dimmed = true);
}
```

Vivid doesn't paint a page behind your view. Fill the outermost node with `theme->body`.

## Use a preset or your own

```c
VividTheme nord, mine = vivid_theme_light();
vivid_theme_preset("nord", &nord);
mine.primary = VV_COLOR(0x0b7285);
vivid_theme_use(ui, &mine, &nord);
```

The presets are `catppuccin`, `nord`, `tokyonight`, `gruvbox`, `dracula` and `solarizedlight`, which is the only light one. `light` and `dark` are the built-in themes. `vivid_theme_use` copies both themes, and `NULL` keeps that side.

## Offer a choice

`VividThemes` holds the themes that your app offers and the one that the user picked. `ThemePicker` shows them.

```c
#include <vivid/kit.h>

enum { PICK = 1 };
typedef struct { VividThemes *themes; const char *saved; } State;

static void view(Vivid *ui, const void *data) {
    const State *state = data;
    bool *begun = vivid_state(ui, vivid_key("begun"), sizeof(*begun), NULL);
    if (begun && !*begun) *begun = true, vivid_themes_choose(ui, state->themes, state->saved);
    Column(.width = VV_FILL, .height = VV_FILL, .padding = 24, .gap = 16, .fill = vivid_theme(ui)->body) {
        Title("Appearance", .order = 3);
        ThemePicker(.themes = state->themes, .grid = true, .action = PICK);
    }
}

static bool update(void *data, VividEvent event) {
    (void)data;
    return event.action == PICK;
}

static void save(void *context, const char *choice) {
    (void)context;
    printf("%s\n", choice); /* Write it to your settings. */
}

static void failed(void *context, const char *path, const char *error) {
    (void)context;
    fprintf(stderr, "%s: %s\n", path, error);
}

int main(int argc, char **argv) {
    State state = {.themes = vivid_themes(true), .saved = "theme:nord"};
    vivid_themes_load(state.themes, "themes", failed, NULL);
    vivid_themes_remember(state.themes, save, NULL);
    const VividApp app = {.title = "Themes", .width = 700, .height = 420, .view = view, .update = update};
    const int result = vivid_run(&app, &state, argc, argv);
    vivid_themes_free(state.themes);
    return result;
}
```

| Function | Purpose |
| --- | --- |
| `vivid_themes(presets)` | Starts with Light and Dark, and with the presets if you pass `true`. |
| `vivid_themes_add`, `vivid_themes_json`, `vivid_themes_load` | Add a theme, a JSON text, or every `.json` file of a folder. A theme replaces the one with its ID. |
| `vivid_themes_pair(themes, light, dark)` | Sets the two themes that follow the system. |
| `vivid_themes_choose(ui, themes, choice)` | Applies `"system"`, `"theme:nord"` or a plain ID. An unknown ID keeps the current choice and returns false. |
| `vivid_themes_toggle(ui, themes)` | Goes from a dark theme to the light one of the pair, and back. |
| `vivid_themes_remember(themes, changed, context)` | Calls `changed` with each new choice, so that you can save it. |

Vivid doesn't save the choice, and it doesn't watch the folder. Load a file again after it changed, then choose its theme once more. There is no built-in editor for themes. To build one, change a copy of a theme, apply it with `vivid_theme_use`, and write it with `vivid_theme_write`.

## Write a theme file

A theme file is a flat JSON object. Every key is optional. The file name without `.json` becomes the ID.

```json
{
  "name": "Harbor",
  "scheme": "dark",
  "primary": "#4dabf7",
  "body": "#101820",
  "surface": "#17212b",
  "surfacehover": "#1f2c38",
  "text": "#e6edf3",
  "dimmed": "#9fb0c0",
  "border": "#2c3a47",
  "radius": "md",
  "spacing": [8, 10, 14, 18, 28]
}
```

| Key | Value |
| --- | --- |
| `name`, `id`, `scheme` | The scheme is `light` or `dark`. Dark is the default. |
| `primary`, `body`, `surface`, `surfacehover`, `text`, `dimmed`, `border`, `selection`, `success`, `warning`, `danger`, `info` | A CSS color: `#rgb`, `#rrggbb`, `#rrggbbaa`, `rgb()`, `hsl()` or a name. |
| `hue`, `shade` | The palette family of the primary color, such as `teal`, and its step from 0 to 9. |
| `palette` | An object with ten colors, from light to dark, for each family that you replace. |
| `spacing`, `radii`, `textsizes` | Five numbers each, for the steps from `xs` to `xl`. |
| `radius` | The corners of components that don't set their own: `xs` to `xl`, `none` or `full`. |
| `lineheight`, `fontfamily`, `monofamily` | A number from 1 to 4, and the names of installed fonts. |

A missing key follows the built-in theme of that scheme. An unknown or repeated key is an error, because it is nearly always a mistake. Errors name the line and the column, and a file with an error adds nothing. Files are limited to 1 MB.

## Use tones and scales

Component colors take a tone or a fixed color. A tone follows the theme.

| Tone | Color |
| --- | --- |
| `VV_ACCENT` | The primary color. |
| `VV_SUCCESS`, `VV_CAUTION`, `VV_DANGER`, `VV_NOTICE` | The theme's success, warning, danger and info. |
| `VV_DIMMED` | Quiet text. |
| `VV_GRAY`, `VV_RED`, `VV_PINK`, `VV_GRAPE`, `VV_VIOLET`, `VV_INDIGO`, `VV_BLUE`, `VV_CYAN`, `VV_TEAL`, `VV_GREEN`, `VV_LIME`, `VV_YELLOW`, `VV_ORANGE` | One family of the palette. |

Tones only work in the kit's members. For a node, turn one into a color with `vivid_tone(ui, VV_TEAL)`, or take one step of a family with `vivid_shade(ui, VV_HUE_TEAL, 7)`.

For a control of your own, `vivid_variant(ui, VV_LIGHT, VV_TEAL)` returns the fill, the fill under the pointer, the ink and the border that a `PushButton` of that variant has.

Sizes, gaps and corners take `VV_XS` to `VV_XL`. Zero selects the default of the component. `VV_SCALE_NONE` removes a gap or a corner, and `VV_SCALE_FULL` makes corners round.

## Theme a part of the window

`Themed` gives the components in its block another theme, such as larger text for a preview or a dark sidebar in a light window:

```c
const VividTheme large = vivid_theme_scaled(vivid_theme(ui), 1.25f);
Themed(&large) {
    Label("The quick brown fox");
    PushButton("Apply", .action = APPLY);
}
```

`vivid_theme_scaled` changes the text sizes, the spacing and the round corners. `Themed` colors no background, so give a dark part a dark fill yourself. Dialogs and toasts that open over the window keep the theme of the app. Don't leave the block with `break`, `return` or `goto`. In a `.vv` file, or where you need to, call `vivid_theme_begin` and `vivid_theme_end` instead.

## Know which colors stay as you wrote them

A color that a preset or a theme file states is used as written, in the places that are named after it: `text` for text, `body` for the page, `dimmed` for quiet text. Three presets state a quiet text color with a contrast below 4.5:1, and Vivid keeps it because it is part of the design.

Colors that Vivid derives are moved toward black or white until small text reaches a contrast of 4.5:1:

- The label or the fill of a button, in every variant and tone.
- A tone used as text, such as an accent, a link or an error message.

A button can therefore be a little darker or lighter than the `primary` you set. Quiet text is measured against the page and the surface of the file, unless the file states `dimmed`. Measure your own pairs with `vivid_contrast(ink, fill)`. The developer tools list text on the screen that is hard to read.
