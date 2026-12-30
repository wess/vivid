#include "../check.h"

#include "../../src/kit/kit.h"
#include <vivid/kit/settings.h>
#include <vivid/kit/surface.h>

enum { PAGE = 1, SEARCH, RESET, THEME, FLIP };
typedef struct {
    int64_t page;
    bool modified, flipped, picker, grid, no_system, disabled;
    size_t count;
    char query[64], chosen[64];
    unsigned pages, searches, resets, picks;
    int64_t reset, picked;
    VividThemes *themes;
} State;

static const VividOption pages[] = {
    {.label = "General", .icon = "settings"}, {.label = "Hidden", .disabled = true}, {.label = "Look",
    .icon = "palette", .group = "More"},
    {.label = "Sound", .group = "More"},
};

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    Column(.width = VV_FILL, .height = VV_FILL, .align = VV_STRETCH) {
        SettingsFooter() Label("Never");
        if (s->picker) {
            ThemePicker(.key = "none");
            ThemePicker(.key = "picker", .themes = s->themes, .grid = s->grid, .no_system = s->no_system,
                .disabled = s->disabled, .action = THEME, .self = VV_SELF_START, .width = 460);
            continue;
        }
        SettingsView(.key = "view", .pages = pages, .count = s->count, .page = s->page, .action = PAGE,
                .search = SEARCH, .query = s->query) {
            SettingsSection("First", .key = "section", .note = "A note") {
                SettingsRow("Fonts", .key = "row", .note = "Which one to use", .modified = s->modified,
                    .action = RESET, .index = 7)
                    ToggleSwitch(NULL, .key = "flip", .checked = s->flipped, .action = FLIP);
                SettingsRow("Plain", .key = "plain", .modified = s->modified, .no_divider = true);
            }
            SettingsSection(NULL, .key = "untitled") Column(.key = "tall", .height = 900, .rigid = true);
            SettingsFooter(.key = "ignored") PushButton("Done", .key = "done", .action = FLIP);
        }
    }
}

static bool update(void *data, VividEvent e) {
    State *s = data;
    switch (e.action) {
        case PAGE: if (e.kind != VV_CHANGE) return false; s->page = e.index; s->pages++; return true;
        case SEARCH: if (e.kind != VV_CHANGE) return false;
        snprintf(s->query, sizeof(s->query), "%s", e.text);
        s->searches++;
        return true;
        case RESET: if (e.kind != VV_PRESS) return false; s->reset = e.index; s->resets++; return true;
        case THEME: if (e.kind != VV_CHANGE) return false;
        snprintf(s->chosen, sizeof(s->chosen), "%s", e.text);
        s->picked = e.index;
        s->picks++;
        return true;
        case FLIP: s->flipped = !s->flipped; return true;
        default: return false;
    }
}

static double now;
static void frame(Vivid *ui) { vivid_frame(ui, 800, 500, 1, now += 0.016); }
static bool idle(Vivid *ui) {
    vivid_blur(ui);
    for (int i = 0; i < 90; ++i) frame(ui);
    return !vivid_changed(ui) && !isfinite(vivid_deadline(ui));
}

static VividRect item(const Vivid *ui, const char *owner, size_t i) {
    VividRect r = {-1, -1, -1, -1};
    vivid_rect(ui, vivid_indexkey(vivid_subkey(vivid_key(owner), "option"), i), &r);
    return r;
}

static void press(Vivid *ui, VividRect r) {
    for (int down = 1; down >= 0; --down) {
        vivid_pointer(ui, r.x + r.w / 2, r.y + r.h / 2, down);
        frame(ui);
    }
}

static void key(Vivid *ui, VividKeyboardKey k) { vivid_keyboard(ui, k, 0); frame(ui); }
static bool shows(Vivid *ui, const char *text) {
    static char tree[131072];
    FILE *file = tmpfile();
    if (!file) return false;
    vivid_tree(ui, file);
    rewind(file);
    tree[fread(tree, 1, sizeof(tree) - 1, file)] = 0;
    fclose(file);
    return strstr(tree, text) != NULL;
}

static void check_view(Vivid *ui, State *s) {
    CHECK(idle(ui) && !shows(ui, "Never") && shows(ui, "More"));
    const VividKey own = vivid_key("view"),
        area = vivid_scrollarea_view(vivid_indexkey(vivid_subkey(own, "page"), 0));
    NEAR(item(ui, "view", 0).h, 30); NEAR(item(ui, "view", 0).w, 174);
    NEAR(rect_of(ui, "section").x, 214); NEAR(rect_of(ui, "section").w, 800 - 190 - 48);
    CHECK(rect_of(ui, "done").y > 450);
    vivid_scroll_set(ui, area, (VividPoint){0, 200});
    frame(ui);
    NEAR(vivid_scroll_offset(ui, area).y, 200);
    press(ui, item(ui, "view", 0));
    press(ui, item(ui, "view", 1));
    CHECK(!s->pages && s->page == 0);
    press(ui, item(ui, "view", 2));
    CHECK(s->pages == 1 && s->page == 2);
    CHECK(vivid_scroll_offset(ui, vivid_scrollarea_view(vivid_indexkey(vivid_subkey(own, "page"), 2))).y ==
        0);
    key(ui, VV_DOWN); CHECK(s->page == 3);
    key(ui, VV_DOWN); CHECK(s->page == 0);
    key(ui, VV_DOWN); CHECK(s->page == 2);
    key(ui, VV_UP); CHECK(s->page == 0);
    key(ui, VV_END); CHECK(s->page == 3);
    key(ui, VV_HOME); CHECK(s->page == 0);
    vivid_keyboard(ui, VV_TAB, 0);
    CHECK(!vivid_focus_within(ui, vivid_subkey(own, "option")) && vivid_focused(ui, "flip"));

    CHECK(vivid_focus_key(ui, vivid_subkey(own, "search")) && shows(ui, "Search settings"));
    vivid_text(ui, "Fo");
    frame(ui);
    CHECK(s->searches == 1 && !strcmp(s->query, "Fo"));
    s->query[0] = 0;
    frame(ui);
    CHECK(!shows(ui, "\"Fo\""));

    CHECK(!vivid_activate(ui, "Reset Fonts"));
    const float height = rect_of(ui, "row").h;
    s->modified = true;
    CHECK(idle(ui) && fabsf(rect_of(ui, "row").h - height) < 0.01f && vivid_activate(ui, "Reset Fonts") &&
        s->resets == 1 && s->reset == 7);
    CHECK(shows(ui, "Changed") && !vivid_activate(ui, "Reset Plain"));
    const VividRect row = rect_of(ui, "row"), flip = rect_of(ui, "flip");
    NEAR(flip.x + flip.w, row.x + row.w);
    NEAR(flip.y + flip.h / 2, row.y + (row.h - 1) / 2);
    CHECK(rect_of(ui, "tall").y > row.y + row.h);
    s->count = 0;
    s->page = 99;
    CHECK(idle(ui));
    s->page = -5;
    CHECK(idle(ui));
    s->count = 4;
    s->page = 0;
}

static void check_match(void) {
    CHECK(vivid_settings_match("", "Font") && vivid_settings_match(NULL, "Font") &&
        vivid_settings_match("  ", NULL));
    CHECK(vivid_settings_match("size FONT", "Font and text size") &&
        !vivid_settings_match("size color", "Font size"));
    CHECK(!vivid_settings_match("a", NULL) && !vivid_settings_match("a", ""));
}

static void check_picker(Vivid *ui, State *s) {
    s->picker = true;
    CHECK(idle(ui));
    const size_t themes = vivid_themes_count(s->themes);
    CHECK(themes > 2 && shows(ui, "System") && rect_of(ui, "none").w < 0);
    NEAR(item(ui, "picker", 0).h, 40); NEAR(item(ui, "picker", 0).w, 460);
    CHECK(item(ui, "picker", themes).w > 0 && item(ui, "picker", themes + 1).w < 0);
    press(ui, item(ui, "picker", 3));
    const VividTheme *third = vivid_themes_at(s->themes, 2);
    CHECK(s->picks == 1 && s->picked == 3 && !strncmp(s->chosen, "theme:", 6) &&
        !strcmp(s->chosen + 6, third->id));
    CHECK(!strcmp(vivid_themes_choice(s->themes), s->chosen) && !strcmp(vivid_theme(ui)->id, third->id));
    key(ui, VV_UP);
    CHECK(s->picks == 2 && s->picked == 2 && !strcmp(vivid_theme(ui)->id, vivid_themes_at(s->themes, 1)->id));
    key(ui, VV_HOME);
    CHECK(s->picks == 3 && s->picked == 0 && !strcmp(s->chosen, "system"));
    key(ui, VV_SPACE);
    CHECK(s->picks == 3);
    CHECK(idle(ui));
    s->grid = true;
    CHECK(idle(ui));
    const VividRect first = item(ui, "picker", 0), fourth = item(ui, "picker", 3);
    NEAR(first.w, 132); NEAR(fourth.x, first.x);
    CHECK(fourth.y > first.y + first.h);
    s->no_system = true;
    CHECK(idle(ui) && item(ui, "picker", themes).w < 0);
    press(ui, item(ui, "picker", 0));
    CHECK(s->picks == 4 && s->picked == 0 && !strcmp(s->chosen + 6, vivid_themes_at(s->themes, 0)->id));
    s->disabled = true;
    CHECK(idle(ui));
    press(ui, item(ui, "picker", 1));
    CHECK(s->picks == 4);
}

int main(void) {
    State s = {.count = 4, .themes = vivid_themes(true)};
    const VividApp app = {.view = view, .update = update};
    Vivid *ui = vivid_create(&app, &s);
    frame(ui);
    check_match();
    check_view(ui, &s);
    check_picker(ui, &s);
    CHECK(!vivid_stats(ui).overflow);
    vivid_destroy(ui);
    vivid_themes_free(s.themes);
    return REPORT("Settings");
}
