#include "../page.h"

enum { PAGE = 1, SEARCH, CHANGE, PICK_LANGUAGE, PICK_HEIGHT, RESET, RESTORE, DONE };
enum { STARTUP, LANGUAGE, UPDATES, BETA, REDUCE, DENSITY, SOUNDS, BADGES, DIGEST, SETTINGS };

typedef struct { int page; const char *section, *label, *note; int64_t usual; } Setting;
static const Setting settings[SETTINGS] = {
    [STARTUP] = {0, "Startup", "Open the last project", "Starts where you left off", 1},
    [LANGUAGE] = {0, "Startup", "Language", "Used after the next start", 0},
    [UPDATES] = {0, "Updates", "Install updates by itself",
    "Downloads in the background and installs when you quit", 1},
    [BETA] = {0, "Updates", "Try early versions", "They change often and may have faults", 0},
    [REDUCE] = {1, "Reading", "Highlight the current line", NULL, 1},
    [DENSITY] = {1, "Reading", "Row height", "How close the rows of lists are", 1},
    [SOUNDS] = {2, "Notifications", "Play a sound", NULL, 0},
    [BADGES] = {2, "Notifications", "Show a count on the app's icon", NULL, 1},
    [DIGEST] = {2, "Notifications", "Send a weekly summary", "By email, on Monday mornings", 0},
};
static const VividOption pages[] = {
    {.label = "General", .icon = "settings"}, {.label = "Appearance", .icon = "palette"},
    {.label = "Notifications", .icon = "bell"}, {.label = "Privacy", .icon = "shield", .group = "Account"},
    {.label = "Billing", .icon = "credit-card", .group = "Account", .disabled = true},
};
static struct {
    bool begun;
    int64_t page, values[SETTINGS];
    char query[80];
    VividThemes *themes;
    char chosen[56];
} state;

static bool shown(int64_t i) {
    char words[256];
    snprintf(words, sizeof(words), "%s %s %s", settings[i].section, settings[i].label,
        settings[i].note ? settings[i].note : "");
    return *state.query ? vivid_settings_match(state.query, words) : settings[i].page == state.page;
}

static void control(Vivid *ui, VividId parent, int64_t i) {
    static const VividOption languages[] = {{.label = "English"},
        {.label = "Portuguese"}, {.label = "Finnish"}};
    static const VividOption heights[] = {{.label = "Small"}, {.label = "Medium"}, {.label = "Large"}};
    if (i == LANGUAGE)
        Select(NULL, .key = "language", .options = languages, .count = 3, .selected = state.values[i],
            .size = VV_XS, .width = 150, .action = PICK_LANGUAGE);
    else if (i == DENSITY)
        SegmentedControl(heights, .key = "density", .count = 3, .selected = state.values[i], .size = VV_XS,
            .action = PICK_HEIGHT);
    else
        ToggleSwitch(NULL, .key = settings[i].label, .checked = state.values[i],
            .action = CHANGE, .index = i);
}

static void rows(Vivid *ui, VividId parent) {
    int64_t found = 0;
    for (int64_t i = 0; i < SETTINGS;) {
        const char *section = settings[i].section;
        int64_t end = i, count = 0;
        while (end < SETTINGS && settings[end].section == section) count += shown(end++);
        found += count;
        if (count) SettingsSection(section)
            for (; i < end; ++i) if (shown(i))
                SettingsRow(settings[i].label, .note = settings[i].note,
                    .modified = state.values[i] != settings[i].usual, .action = RESET, .index = i)
                    control(ui, parent, i);
        i = end;
    }
    if (*state.query && !found)
        Label("No setting matches your search.", .size = VV_SM, .dimmed = true, .margin = {24, 0, 0, 0});
}

static void view(Vivid *ui, VividId parent) {
    if (!state.begun) {
        state.begun = true;
        for (int i = 0; i < SETTINGS; ++i) state.values[i] = settings[i].usual;
        state.values[SOUNDS] = 1;
        state.values[BETA] = 1;
        state.themes = vivid_themes(true);
    }
    Section("SettingsView") Column(.height = 520, .border = 1, .padding = 1,
        .outline = vivid_theme(ui)->border, .align = VV_STRETCH)
        SettingsView(.pages = pages, .count = 5, .page = state.page, .action = PAGE, .search = SEARCH,
                .query = state.query, .label = "Settings") {
            rows(ui, parent);
            if (!*state.query && state.page == 1)
                SettingsSection("Theme", .note = "Applies to every window at once.")
                ThemePicker(.themes = state.themes);
            if (!*state.query && state.page == 3) SettingsSection("Privacy")
                SettingsRow("Share crash reports", .note = "Without names or file contents",
                    .modified = true, .no_divider = true)
                    ToggleSwitch(NULL, .key = "crash", .checked = true);
            SettingsFooter(.justify = VV_ALIGN_END) {
                PushButton("Restore defaults", .variant = VV_NEUTRAL, .size = VV_XS, .action = RESTORE);
                PushButton("Done", .size = VV_XS, .action = DONE);
            }
        }
    Section("ThemePicker") {
        ThemePicker(.themes = state.themes, .key = "cards", .grid = true);
        Label(vivid_format(ui, "The choice to save is \"%s\".", vivid_themes_choice(state.themes)),
            .size = VV_SM, .dimmed = true);
    }
}

static bool update(VividEvent e) {
    switch (e.action) {
        case PAGE: state.page = e.index; *state.query = 0; return true;
        case SEARCH:
            if (e.kind == VV_CHANGE) snprintf(state.query, sizeof(state.query), "%s", e.text ? e.text : "");
        return true;
        case CHANGE: if (e.kind == VV_CHANGE) state.values[e.index] = e.value > 0; return true;
        case PICK_LANGUAGE: if (e.kind == VV_CHANGE) state.values[LANGUAGE] = e.index; return true;
        case PICK_HEIGHT: state.values[DENSITY] = e.index; return true;
        case RESET: state.values[e.index] = settings[e.index].usual; return true;
        case RESTORE: for (int i = 0; i < SETTINGS; ++i) state.values[i] = settings[i].usual; return true;
        case DONE: return true;
        default: return false;
    }
}

const Page page_settings = {"Settings", "settings", view, update};
