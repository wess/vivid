#include "../kit.h"

typedef struct {
    const char *id, *name;
    bool dark;
    uint32_t primary, body, surface, hover, text, dimmed, border, success, warning, danger, info;
} Preset;

static const Preset presets[] = {
    {"catppuccin", "Catppuccin Mocha", true, 0x89b4fa, 0x1e1e2e, 0x181825, 0x313244, 0xcdd6f4, 0xa6adc8,
     0x45475a, 0xa6e3a1, 0xf9e2af, 0xf38ba8, 0x89dceb},
    {"nord", "Nord", true, 0x88c0d0, 0x2e3440, 0x3b4252, 0x434c5e, 0xeceff4, 0xd8dee9,
     0x4c566a, 0xa3be8c, 0xebcb8b, 0xbf616a, 0x81a1c1},
    {"tokyonight", "Tokyo Night", true, 0x7aa2f7, 0x1a1b26, 0x16161e, 0x292e42, 0xc0caf5, 0x565f89,
     0x3b4261, 0x9ece6a, 0xe0af68, 0xf7768e, 0x7dcfff},
    {"gruvbox", "Gruvbox", true, 0xfe8019, 0x282828, 0x3c3836, 0x504945, 0xebdbb2, 0xa89984,
     0x665c54, 0xb8bb26, 0xfabd2f, 0xfb4934, 0x83a598},
    {"dracula", "Dracula", true, 0xbd93f9, 0x282a36, 0x21222c, 0x44475a, 0xf8f8f2, 0x6272a4,
     0x44475a, 0x50fa7b, 0xf1fa8c, 0xff5555, 0x8be9fd},
    {"solarizedlight", "Solarized Light", false, 0x268bd2, 0xfdf6e3, 0xeee8d5, 0xe4dcc4, 0x657b83, 0x93a1a1,
     0xd5cdb4, 0x859900, 0xb58900, 0xdc322f, 0x2aa198},
};

bool vivid_theme_preset(const char *name, VividTheme *theme) {
    if (!name || !theme) return false;
    if (!strcmp(name, "light") || !strcmp(name, "dark")) {
        *theme = *name == 'd' ? vivid_theme_dark() : vivid_theme_light();
        return true;
    }
    for (size_t i = 0; i < sizeof(presets) / sizeof(*presets); ++i) {
        const Preset *p = &presets[i];
        if (strcmp(p->id, name)) continue;
        VividTheme t = p->dark ? vivid_theme_dark() : vivid_theme_light();
        snprintf(t.id, sizeof(t.id), "%s", p->id);
        snprintf(t.name, sizeof(t.name), "%s", p->name);
        const struct { VividColor *to; uint32_t from; } colors[] = {
            {&t.primary, p->primary}, {&t.body, p->body}, {&t.surface, p->surface}, {&t.hover, p->hover},
            {&t.text, p->text}, {&t.dimmed, p->dimmed}, {&t.border, p->border}, {&t.success, p->success},
            {&t.warning, p->warning}, {&t.danger, p->danger}, {&t.info, p->info},
        };
        for (size_t c = 0; c < sizeof(colors) / sizeof(*colors); ++c)
            *colors[c].to = vivid_color(colors[c].from, 1);
        t.selection = vivid_alpha(t.primary, 0.3f);
        *theme = t;
        return true;
    }
    return false;
}
