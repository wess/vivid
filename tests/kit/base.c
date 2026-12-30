#include "../check.h"

#include <vivid/kit.h>
#include "../../src/kit/kit.h"

typedef struct {
    char name[32];
    int64_t fruit, index;
    bool on, open;
    unsigned presses, invoked, submits;
    VividEventKind last;
} State;
enum { SAVE = 1, NAME, FRUIT, ON, SHUT, COPY, MAIL };

static const VividOption fruits[] = {{.label = "Apple"}, {.label = "Banana"}, {.label = "Blueberry"},
    {.label = "Cherry", .disabled = true}, {.label = "Date"}};
static const VividMenuItem share[] = {{"Email", .action = MAIL}};
static const VividMenuItem items[] = {{"Copy", .action = COPY}, {0}, {"Off", .disabled = true},
    {"Share", .items = share, .count = 1}};

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    Column(.padding = 20, .gap = 10, .width = 300, .align = VV_STRETCH) {
        PushButton("Save", .action = SAVE, .index = 7, .key = "save");
        PushButton("Never", .action = SAVE, .disabled = true);
        TextInput("Name", .value = s->name, .action = NAME, .key = "name", .clearable = true);
        Select("Fruit", .options = fruits, .count = 5, .selected = s->fruit, .action = FRUIT, .key = "fruit");
        ToggleSwitch("On", .checked = s->on, .action = ON, .key = "on");
        Menu("More", .items = items, .count = 4, .key = "more");
        Modal("Sure?", .open = s->open, .action = SHUT, .key = "modal")
            PushButton("OK", .action = SHUT, .key = "ok");
    }
}

static bool update(void *data, VividEvent e) {
    State *s = data;
    s->last = e.kind;
    if (e.kind == VV_INVOKE) { s->invoked = e.action; return true; }
    switch (e.action) {
        case SAVE: s->presses++; s->index = e.index; return true;
        case NAME:
            if (e.kind == VV_SUBMIT) s->submits++;
            else if (e.kind == VV_CHANGE) snprintf(s->name, sizeof(s->name), "%s", e.text);
            return true;
        case FRUIT: s->fruit = e.index; return true;
        case ON: s->on = e.value > 0; return true;
        case SHUT: s->open = false; return true;
        default: return false;
    }
}

static double now;
static void frame(Vivid *ui) { vivid_frame(ui, 400, 500, 1, now += 0.016); }
static void click(Vivid *ui, float x, float y) {
    vivid_pointer(ui, x, y, 1);
    frame(ui);
    vivid_pointer(ui, x, y, 0);
    frame(ui);
}

static void click_key(Vivid *ui, const char *key) {
    const VividRect r = rect_of(ui, key);
    click(ui, r.x + r.w / 2, r.y + r.h / 2);
}

static void key(Vivid *ui, VividKeyboardKey k) { vivid_keyboard(ui, k, 0); frame(ui); }

static void themes(Vivid *ui) {
    VividTheme t;
    static const char *const names[] = {"light", "dark", "catppuccin", "nord", "tokyonight", "gruvbox",
        "dracula", "solarizedlight"};
    for (unsigned i = 0; i < 8; ++i) {
        CHECK(vivid_theme_preset(names[i], &t));
        CHECK(!strcmp(t.id, names[i]));
    }
    CHECK(!vivid_theme_preset("nope", &t));
    vivid_theme_scheme(ui, VV_SCHEME_LIGHT);
    CHECK(!vivid_theme(ui)->dark);
    vivid_theme_scheme(ui, VV_SCHEME_DARK);
    CHECK(vivid_theme(ui)->dark);
    CHECK(vivid_theme_preset("nord", &t) && vivid_theme_use(ui, NULL, &t));
    CHECK(!strcmp(vivid_theme(ui)->id, "nord"));
    const VividColor danger = vivid_tone(ui, VV_DANGER);
    CHECK(!memcmp(&danger, &t.danger, sizeof(danger)));
    const VividColor fixed = vivid_tone(ui, VV_COLOR(0x123456)), same = VV_COLOR(0x123456);
    CHECK(!memcmp(&fixed, &same, sizeof(same)));
    CHECK(vivid_icon_known("chevron-down") && vivid_icon_known("a-arrow-down") &&
        vivid_icon_known("zoom-out"));
    CHECK(!vivid_icon_known("not-an-icon") && !vivid_icon_known(NULL));
}

static void controls(Vivid *ui, State *s) {
    click_key(ui, "save");
    CHECK(s->presses == 1 && s->index == 7);
    vivid_focus(ui, "save");
    key(ui, VV_ENTER);
    CHECK(s->presses == 2);
    CHECK(!vivid_activate(ui, "Never"));
    CHECK(vivid_activate(ui, "On") && s->on);
    frame(ui);

    click_key(ui, "name");
    CHECK(vivid_focused(ui, "name"));
    vivid_text(ui, "Ada");
    frame(ui);
    CHECK(!strcmp(s->name, "Ada"));
    key(ui, VV_ENTER);
    CHECK(s->submits == 1);
    snprintf(s->name, sizeof(s->name), "Grace");
    frame(ui);
    vivid_text(ui, "!");
    CHECK(!strcmp(s->name, "Gra!ce"));
    frame(ui);
    CHECK(vivid_activate(ui, "Clear") && !*s->name);
    frame(ui);
    CHECK(vivid_focused(ui, "name"));
}

static void picks(Vivid *ui, State *s) {
    s->fruit = VV_NO_OPTION;
    frame(ui);
    click_key(ui, "fruit");
    const VividRect at = rect_of(ui, "fruit");
    key(ui, VV_DOWN);
    key(ui, VV_DOWN);
    key(ui, VV_ENTER);
    CHECK(s->fruit == 1);
    CHECK(vivid_focused(ui, "fruit"));
    key(ui, VV_DOWN);
    vivid_text(ui, "b");
    frame(ui);
    key(ui, VV_ENTER);
    CHECK(s->fruit == 2);
    key(ui, VV_DOWN);
    key(ui, VV_DOWN);
    key(ui, VV_ENTER);
    CHECK(s->fruit == 4);
    key(ui, VV_DOWN);
    key(ui, VV_UP);
    key(ui, VV_ESCAPE);
    CHECK(s->fruit == 4 && vivid_focused(ui, "fruit"));
    click(ui, at.x + 10, at.y + 10);
    CHECK(vivid_stats(ui).layers == 1);
    click(ui, at.x + 10, at.y + 10);
    CHECK(vivid_stats(ui).layers == 0);
    click(ui, at.x + 10, at.y + 10);
    click_key(ui, "save");
    CHECK(vivid_stats(ui).layers == 0 && vivid_focused(ui, "save") && s->presses == 3);
    click(ui, at.x + 10, at.y + 10);
    click(ui, at.x + 20, at.y + at.h + 24);
    CHECK(s->fruit == 0);
}

static void menu(Vivid *ui, State *s) {
    click_key(ui, "more");
    CHECK(vivid_stats(ui).layers == 1);
    key(ui, VV_DOWN);
    key(ui, VV_ENTER);
    CHECK(s->invoked == COPY && vivid_stats(ui).layers == 0 && vivid_focused(ui, "more"));
    key(ui, VV_DOWN);
    key(ui, VV_UP);
    key(ui, VV_RIGHT);
    CHECK(vivid_stats(ui).layers == 2);
    key(ui, VV_LEFT);
    CHECK(vivid_stats(ui).layers == 1);
    key(ui, VV_RIGHT);
    key(ui, VV_ENTER);
    CHECK(s->invoked == MAIL && vivid_stats(ui).layers == 0);
    key(ui, VV_DOWN);
    key(ui, VV_ESCAPE);
    CHECK(vivid_stats(ui).layers == 0);
}

static void modal(Vivid *ui, State *s) {
    vivid_focus(ui, "save");
    s->open = true;
    frame(ui);
    CHECK(!vivid_focused(ui, "save"));
    const unsigned before = s->presses;
    click_key(ui, "save");
    CHECK(s->presses == before && !s->open && s->last == VV_DISMISS);
    s->open = true;
    frame(ui);
    for (int i = 0; i < 5; ++i) {
        key(ui, VV_TAB);
        CHECK(!vivid_focused(ui, "save") && !vivid_focused(ui, "name"));
    }
    key(ui, VV_ESCAPE);
    CHECK(!s->open && vivid_focused(ui, "save"));
    s->open = true;
    frame(ui);
    click_key(ui, "ok");
    CHECK(!s->open);
}

static VividColor on(VividColor top, VividColor below) {
    return vivid_mix(below, vivid_alpha(top, 1), top.a);
}

static void contrast(void) {
    static const char *const names[] = {"light", "dark", "catppuccin", "nord", "tokyonight", "gruvbox",
        "dracula", "solarizedlight"};
    unsigned bad = 0;
    for (unsigned i = 0; i < sizeof(names) / sizeof(*names); ++i) {
        VividTheme t;
        CHECK(vivid_theme_preset(names[i], &t));
        if (i < 2) {
            const VividColor inks[] = {t.text, t.dimmed}, grounds[] = {t.body, t.surface, t.hover};
            for (unsigned k = 0; k < 6; ++k) bad += vivid_contrast(inks[k / 3], grounds[k % 3]) < 4.5f;
        }
        for (unsigned tone = 0; tone <= VV_TONE_DIMMED; ++tone)
            for (unsigned v = VV_FILLED; v <= VV_WHITE; ++v) {
            if (v == VV_NEUTRAL) continue;
            const VvSurface s = vv_surface(&t, VV_TONE(tone), (VividVariant)v);
            const VividColor grounds[] = {on(s.fill, t.body), on(s.fill, t.surface), on(s.hover, t.body),
                on(s.hover, t.surface)};
            for (unsigned k = 0; k < 4; ++k)
                if (vivid_contrast(s.ink, grounds[k]) < 4.5f) {
                    if (!bad++)
                        fprintf(stderr, "%s: tone %u, variant %u, ground %u: %.2f\n", names[i], tone, v, k,
                            (double)vivid_contrast(s.ink, grounds[k]));
                }
        }
    }
    CHECK(!bad);
    const VividColor ink = VV_COLOR(0x1864ab), grounds[] = {VV_COLOR(0xffffff), VV_COLOR(0x000000)};
    const VividColor kept = vv_legible(ink, grounds, 1);
    CHECK(!memcmp(&kept, &ink, sizeof(ink)));
    (void)vv_legible(ink, grounds, 2);
    (void)vv_legible(ink, grounds, 0);
}

int main(void) {
    contrast();
    State s = {.fruit = VV_NO_OPTION};
    const VividApp app = {.view = view, .update = update};
    Vivid *ui = vivid_create(&app, &s);
    frame(ui);
    themes(ui);
    frame(ui);
    controls(ui, &s);
    picks(ui, &s);
    menu(ui, &s);
    modal(ui, &s);
    CHECK(!vivid_stats(ui).overflow);
    vivid_destroy(ui);
    return REPORT("Kit");
}
