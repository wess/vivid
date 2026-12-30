#include "../temp.h"
#include "../check.h"

#include "../../src/kit/theme/theme.h"

#include <locale.h>

#include "theme/json.h"
#include "theme/contrast.h"
#include "theme/part.h"

static void colors(void) {
    static const struct { const char *text; VividColor c; } good[] = {
        {"#f00", {1, 0, 0, 1}}, {"#0f08", {0, 1, 0, 0x88 / 255.0f}}, {"#0000FF", {0, 0, 1, 1}},
        {" #00ff0080 ", {0, 1, 0, 0x80 / 255.0f}}, {"rgb(255, 0, 0)", {1, 0, 0, 1}}, {"RGB (0 255 0)",
        {0, 1, 0, 1}}, {"rgba(0,0,255,.5)", {0, 0, 1, 0.5f}}, {"rgb(100% 0% 0% / 25%)", {1, 0, 0, 0.25f}},
        {"rgb(999, -5, 0)", {1, 0, 0, 1}}, {"hsl(0, 100%, 50%)", {1, 0, 0, 1}}, {"hsl(480deg 100% 50%)",
        {0, 1, 0, 1}}, {"hsla(-120, 100, 50, 0.5)", {0, 0, 1, 0.5f}}, {"red", {1, 0, 0, 1}}, {"RebeccaPurple",
        {0.4f, 0.2f, 0.6f, 1}}, {"transparent", {0, 0, 0, 0}},
    };
    static const char *const bad[] = {"", "#", "#12", "#12345", "#1234567", "#ggg", "rgb(1,2)",
        "rgb(1,2,3,4,5)", "rgb(1,2,3", "rgb 1,2,3", "rgb(1deg,2,3)", "rgb(1,2,3)x", "rgb(0x10,2,3)",
        "rgb(nan,2,3)", "rgb(1,2,3,1e999)", "rgb(1.2.3.4)", "hsl(a,b,c)", "nocolor", "redd", "cmyk(1,2,3)"};
    for (unsigned i = 0; i < sizeof(good) / sizeof(*good); ++i) {
        VividColor c = {9, 9, 9, 9};
        const VividColor want = good[i].c;
        CHECK(vivid_css(good[i].text, &c));
        const bool same = fabsf(c.r - want.r) + fabsf(c.g - want.g) + fabsf(c.b - want.b) +
            fabsf(c.a - want.a) < 0.001f;
        if (!same) fprintf(stderr, "color: %s\n", good[i].text);
        CHECK(same);
    }
    for (unsigned i = 0; i < sizeof(bad) / sizeof(*bad); ++i) {
        VividColor c;
        const bool taken = vivid_css(bad[i], &c);
        if (taken) fprintf(stderr, "color: %s\n", bad[i]);
        CHECK(!taken);
    }
}

static bool same(VividColor a, VividColor b) {
    return fabsf(a.r - b.r) + fabsf(a.g - b.g) + fabsf(a.b - b.b) + fabsf(a.a - b.a) < 0.012f;
}

static void parsing(void) {
    VividTheme t;
    char error[200];
#define READ(text) vivid_theme_json(text, strlen(text), &t, error, sizeof(error))
#define REFUSED(text, message) do { CHECK(!READ(text)); if (strcmp(error, message)) fprintf(stderr, "got: %s\n", error); CHECK(!strcmp(error, message)); } while (0)
    CHECK(READ("{\"$schema\": \"x\", \"name\": \"Midnight Oil\", \"primary\": \"#ff8800\", \"body\": \"rgb(1, 2, 3)\", \"radius\": \"lg\", \"fontfamily\": \"Inter\"}"));
    CHECK(!*error && t.dark && !strcmp(t.id, "midnightoil") && !strcmp(t.name, "Midnight Oil") &&
        !strcmp(t.font, "Inter") && t.corners == VV_LG);
    CHECK(same(t.primary, vivid_color(0xff8800, 1)) && same(t.selection, vivid_color(0xff8800, 0.3f)) &&
        same(t.text, vivid_theme_dark().text));
    CHECK(READ("{\"text\": \"black\", \"scheme\": \"light\"}") && !t.dark &&
        same(t.body, vivid_theme_light().body) && !strcmp(t.id, "custom") && !strcmp(t.name, "Custom"));
    CHECK(READ("{\"hue\": \"green\", \"shade\": 5}") && same(t.primary, t.palette[VV_HUE_GREEN][5]));
    CHECK(READ("{}"));
    CHECK(READ("{\"scheme\": \"light\", \"body\": \"#777777\", \"surface\": \"#808080\"}") &&
        same(vv_legible(t.dimmed, &t.body, 1), t.dimmed));
    CHECK(READ("{\"scheme\": \"light\", \"body\": \"#777777\", \"dimmed\": \"#888888\"}") &&
        same(t.dimmed, vivid_color(0x888888, 1)));
    t.shade = 77;
    REFUSED("{\"primray\": \"red\"}", "Line 1, column 2: Unknown key \"primray\".");
    CHECK(t.shade == 77);
    REFUSED("{\n  \"primary\": \"reddish\"\n}", "Line 2, column 14: Unknown color \"reddish\".");
    REFUSED("{\"primary\": 5}", "Line 1, column 13: Expected a string.");
    REFUSED("{\"scheme\": \"dim\"}", "Line 1, column 12: Unknown value \"dim\".");
    REFUSED("{\"body\": \"red\", \"body\": \"blue\"}", "Line 1, column 17: Repeated key \"body\".");
    REFUSED("{\"shade\": 12}", "Line 1, column 11: Use a number from 0 to 9.");
    REFUSED("{\"shade\": 1.5}", "Line 1, column 11: Expected a whole number.");
    REFUSED("{\"spacing\": [1, 2, 3]}", "Line 1, column 21: Expected a number.");
    REFUSED("{\"spacing\": [1, 2, 3, 4, 5, 6]}", "Line 1, column 29: Expected 5 values.");
    REFUSED("{\"palette\": {\"mauve\": []}}", "Line 1, column 14: Unknown palette color \"mauve\".");
    REFUSED("{\"name\": \"a\\u0007b\"}", "Line 1, column 10: Control characters aren't allowed here.");
    REFUSED("[]", "Line 1, column 1: Expected an object.");
    REFUSED("{\"radius\": \"\"}", "Line 1, column 12: Unknown value \"\".");
    CHECK(!vivid_theme_json(NULL, 0, &t, error, sizeof(error)) && !strcmp(error, "There is no theme."));
    CHECK(!vivid_theme_json("{}", SIZE_MAX, &t, error, sizeof(error)) &&
        !strcmp(error, "The theme is larger than 1 MB."));
    CHECK(!vivid_theme_json("{", 1, &t, NULL, 0) && !vivid_theme_json("{", 1, &t, error, 5) &&
        strlen(error) == 4);
    char name[120] = "{\"name\": \"";
    memset(name + 10, 'x', 80);
    memcpy(name + 90, "\"}", 3);
    REFUSED(name, "Line 1, column 10: Use at most 63 bytes here.");
}

static void writing(void) {
    static char text[8192];
    VividTheme custom = vivid_theme_light(), back;
    snprintf(custom.id, sizeof(custom.id), "mine");
    snprintf(custom.name, sizeof(custom.name), "My \"theme\" \xc3\xa9");
    custom.hue = VV_HUE_TEAL; custom.shade = 7; custom.corners = VV_SCALE_FULL; custom.line_height = 1.4f;
    custom.spacing[2] = 14.5f; custom.radius[0] = 1; custom.text_size[4] = 22;
    custom.palette[VV_HUE_PINK][3] = vivid_color(0x123456, 1);
    custom.selection = vivid_color(0x00ff00, 0.5f);
    snprintf(custom.mono, sizeof(custom.mono), "Menlo");
    VividThemes *all = vivid_themes(true);
    vivid_themes_add(all, &custom);
    CHECK(vivid_themes_count(all) == 9);
    for (size_t i = 0; i < vivid_themes_count(all); ++i) {
        const VividTheme *t = vivid_themes_at(all, i);
        const size_t n = vivid_theme_write(t, text, sizeof(text));
        CHECK(n && n < sizeof(text) && strlen(text) == n && vivid_theme_write(t, NULL, 0) == n);
        CHECK(vivid_theme_json(text, n, &back, NULL, 0));
        CHECK(!strcmp(back.id, t->id) && !strcmp(back.name, t->name) && back.dark == t->dark &&
            back.corners == t->corners);
        CHECK(back.hue == t->hue && back.shade == t->shade && !strcmp(back.mono, t->mono) &&
            fabsf(back.line_height - t->line_height) < 0.001f);
        for (unsigned c = 0; c < VV_THEME_COLORS; ++c)
            CHECK(same(*vv_theme_color(&back, c), *vv_theme_color((VividTheme *)t, c)));
        for (unsigned s = 0; s < 5; ++s)
            CHECK(back.spacing[s] == t->spacing[s] && back.radius[s] == t->radius[s] &&
                back.text_size[s] == t->text_size[s]);
        CHECK(same(back.palette[VV_HUE_PINK][3], t->palette[VV_HUE_PINK][3]));
    }
    char small[10];
    CHECK(vivid_theme_write(&custom, small, sizeof(small)) > 100 && strlen(small) == 9 &&
        vivid_theme_write(NULL, small, 10) == 0 && !*small);
    vivid_themes_free(all);
}

typedef struct { unsigned changes, failures; char choice[64], error[240]; } Seen;
static void changed(void *context, const char *choice) {
    Seen *seen = context;
    seen->changes++;
    snprintf(seen->choice, sizeof(seen->choice), "%s", choice);
}

static void failed(void *context, const char *path, const char *error) {
    Seen *seen = context;
    seen->failures++;
    CHECK(strstr(path, "broken.json"));
    snprintf(seen->error, sizeof(seen->error), "%s", error);
}

static void view(Vivid *ui, const void *data) {
    (void)data;
    vivid_node(ui, VV_ROOT, (VividNode){.width = 10});
}

static void put(const char *folder, const char *name, const char *text) {
    char path[600];
    snprintf(path, sizeof(path), "%s/%s", folder, name);
    FILE *file = fopen(path, "wb");
    CHECK(file != NULL);
    if (file) { fputs(text, file); fclose(file); }
}

static void manager(const char *folder) {
    Seen seen = {0};
    Vivid *ui = vivid_create(&(VividApp){.view = view}, NULL);
    VividThemes *t = vivid_themes(true);
    const char *path;
    CHECK(vivid_themes_count(t) == 8 && !strcmp(vivid_themes_at(t, 0)->id, "light") &&
        !vivid_themes_at(t, 8) && !vivid_themes_find(t, "none"));
    CHECK(!strcmp(vivid_themes_choice(t), "system") && vivid_themes_source(t, 3, &path) == VV_THEME_BUILTIN &&
        !path);
    vivid_themes_remember(t, changed, &seen);
    CHECK(vivid_themes_choose(ui, t, " theme:nord\n") && !strcmp(vivid_theme(ui)->id, "nord") &&
        !strcmp(seen.choice, "theme:nord") && seen.changes == 1);
    CHECK(vivid_themes_choose(ui, t, "nord") && seen.changes == 1);
    CHECK(!vivid_themes_choose(ui, t, "gone") && !strcmp(vivid_themes_choice(t), "theme:nord"));
    CHECK(!vivid_themes_choose(ui, t,
        "theme:an id that is far too long to be the id of any theme in the registry"));
    vivid_themes_toggle(ui, t);
    CHECK(!strcmp(vivid_theme(ui)->id, "light") && !strcmp(vivid_themes_choice(t), "theme:light"));
    vivid_themes_toggle(ui, t);
    CHECK(!strcmp(vivid_theme(ui)->id, "dark"));
    CHECK(!vivid_themes_pair(t, "solarizedlight", "gone") &&
        vivid_themes_pair(t, "solarizedlight", "dracula"));
    CHECK(vivid_themes_choose(ui, t, "auto") && vivid_theme_choice(ui) == VV_SCHEME_SYSTEM &&
        !strcmp(seen.choice, "system"));
    vv_appearance(ui->hub, true);
    CHECK(!strcmp(vivid_theme(ui)->id, "dracula"));
    vv_appearance(ui->hub, false);
    CHECK(!strcmp(vivid_theme(ui)->id, "solarizedlight"));

    char error[200];
    const char *json = "{\"primary\": \"red\"}";
    CHECK(vivid_themes_json(t, "Deep_sea", json, strlen(json), error, sizeof(error)) &&
        !strcmp(vivid_themes_find(t, "deep_sea")->name, "Deep Sea"));
    CHECK(!vivid_themes_json(t, "x", "{", 1, error, sizeof(error)) && *error);
    CHECK(!vivid_themes_json(t, "an id that is far too long to be the id of any theme in the registry", json,
        strlen(json), error, sizeof(error)));
    const size_t before = vivid_themes_count(t);
    CHECK(vivid_themes_load(t, "/no/such/folder", failed, &seen) == 0 && !seen.failures);
    if (folder) {
        put(folder, "zebra.json", "{\"name\": \"Zebra\", \"scheme\": \"light\"}");
        put(folder, "Aqua-Marine.json", "{\"primary\": \"aquamarine\"}");
        put(folder, "broken.json", "{\n\"primary\": \"\"}");
        put(folder, "notes.txt", "hello");
        CHECK(vivid_themes_load(t, folder, failed, &seen) == 2 && seen.failures == 1 &&
            vivid_themes_count(t) == before + 2);
        CHECK(!strcmp(seen.error, "Line 2, column 12: Unknown color \"\"."));
        CHECK(!strcmp(vivid_themes_at(t, before)->id, "aqua-marine") &&
            !strcmp(vivid_themes_at(t, before)->name, "Aqua Marine"));
        CHECK(vivid_themes_source(t, before + 1, &path) == VV_THEME_FILE && strstr(path, "zebra.json"));
        CHECK(vivid_themes_load(t, folder, NULL, NULL) == 2 && vivid_themes_count(t) == before + 2);
        static const char *const names[] = {"zebra.json", "Aqua-Marine.json", "broken.json", "notes.txt"};
        for (unsigned i = 0; i < 4; ++i) {
            char file[600];
            snprintf(file, sizeof(file), "%s/%s", folder, names[i]);
            remove(file);
        }
    }
    CHECK(!vivid_themes_choose(NULL, t, "nord") && !vivid_themes_choose(ui, NULL, "nord") &&
        !vivid_themes_count(NULL));
    vivid_themes_free(NULL);
    vivid_themes_free(t);
    CHECK(!strcmp(vivid_theme(ui)->id, "solarizedlight"));
    vivid_destroy(ui);
}

static void variants(void) {
    Vivid *ui = vivid_create(&(VividApp){.view = view}, NULL);
    for (int hue = VV_HUE_DARK; hue < VV_HUES; ++hue)
        for (int v = VV_FILLED; v <= VV_WHITE; ++v) {
            const VividVariantColors c = vivid_variant(ui, (VividVariant)v, VV_TONE(hue));
            const VvSurface own = vv_surface(vivid_theme(ui), VV_TONE(hue), (VividVariant)v);
            CHECK(!memcmp(&c, &own, sizeof(c)) && c.ink.a > 0);
        }
    CHECK(same(vivid_variant(ui, VV_VARIANT_AUTO, (VividColor){0}).fill,
        vivid_variant(ui, VV_FILLED, VV_ACCENT).fill));
    vivid_destroy(ui);
}

int main(int count, char **args) {
    variants();
    char made[256];
    char *folder = temp_folder(made, sizeof(made)) ? made : NULL;
    CHECK(folder);
    (void)count; (void)args;
    grammar();
    values();
    colors();
    parsing();
    writing();
    manager(folder);
    contrast();
    parts();
    if (folder) rmdir(folder);
    return REPORT("Theme");
}
