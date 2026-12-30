#include "../temp.h"
#include "../check.h"

#include "../../src/kit/surface/surface.h"
#include <vivid/kit/data.h>

#include <stdatomic.h>

typedef struct {
    bool open, collapsed, away, shrink;
    int64_t slide, slides;
    float every;
    unsigned changes, presses;
    const unsigned char *data;
    size_t bytes;
    const char *url, *path;
    unsigned many;
    VividBars bars;
    int part;
} State;
enum { SPOIL = 1, SLIDE, FOLD, ACT };

static const char *const drawing =
    "<svg viewBox='0 0 200 100'><path d='M0 0H200V100H0Z' fill='#ff0000'/></svg>";

static void boxes(Vivid *ui, VividId parent) {
    Card(.key = "card", .width = 200) {
        CardSection(.key = "first", .border = true) Column(.height = 30);
        Label("Words", .key = "words");
        CardSection(.key = "last", .last = true, .padding = VV_XS) Label("End", .key = "end");
    }
    CardSection(.key = "alone") Column(.height = 5);
    Divider(.key = "rule");
    Divider(.key = "named", .label = "or");
    Row(.height = 24) {
        Divider(.key = "tall", .vertical = true);
        Divider(.key = "both", .vertical = true, .label = "x", .dashed = true);
    }
    Indicator(.key = "dot") PushButton("Under", .action = ACT);
    Indicator(.key = "count", .label = "128") Column(.width = 20, .height = 20);
    Indicator(.key = "none", .hidden = true, .label = "9") Column(.width = 20, .height = 20);
    ThemeIcon("bell", .key = "themeicon", .size = VV_XL);
    ThemeIcon("not an icon", .key = "unknown");
    Panel("Panel", .key = "panel", .note = "A note", .collapsible = true,
            .collapsed = ((const State *)ui->state)->collapsed, .action = FOLD) {
        PanelActions(.key = "ignored") PushButton("Act", .key = "act", .action = ACT);
        PushButton("Inside", .key = "inside", .action = ACT);
        PanelFooter() PushButton("Foot", .key = "foot", .action = ACT);
    }
    Panel(NULL, .key = "bare") PanelActions() PushButton("Bare", .key = "bareact", .action = ACT);
    PanelFooter() Label("Never");
    Panel("Own icon", .key = "owned", .collapsible = true) {
        PanelIcon(.key = "ignored") PushButton("Face", .key = "face", .width = 60,
            .height = 50, .action = ACT);
        Label("Body");
    }
    Panel("Own icon", .key = "empty") Label("Body");
    Panel(NULL, .key = "iconbare") PanelIcon() PushButton("Face", .key = "bareface", .width = 60,
        .height = 50, .action = ACT);
    About("App", .icon = "box", .version = "1.2", .date = " unknown ", .height = 200) Anchor("Site");
    About("App", .key = "about2", .build = VV_BUILD_RELEASED, .date = "2026-01-02 ",
        .credits = "Us", .height = 200);
}

static void moving(Vivid *ui, VividId parent, const State *s) {
    Spoiler(.key = "long", .expanded = s->open, .action = SPOIL, .limit = 50) Column(.key = "tallest",
        .height = s->shrink ? 20 : 300, .rigid = true);
    Spoiler(.key = "short", .action = SPOIL) Column(.height = 40);
    Carousel(.key = "deck", .count = s->slides, .index = s->slide, .action = SLIDE,
        .autoplay = s->every, .no_wrap = s->shrink)
        Label(vivid_format(ui, "Slide number %d", (int)s->slide), .key = "slide");
}

static void pictures(Vivid *ui, VividId parent, const State *s) {
    Picture(.key = "drawing", .svg = drawing);
    Picture(.key = "wide", .svg = drawing, .width = 60);
    Picture(.key = "round", .svg = drawing, .width = 40, .circle = true);
    Picture(.key = "missing", .file = "/no/such/picture.png", .width = 80) Label("Instead", .key = "instead");
    Picture(.key = "nothing");
    if (s->away) Column(.height = 3000, .rigid = true);
    Picture(.key = "film", .data = s->data, .bytes = s->bytes);
    Picture(.key = "still", .data = s->data, .bytes = s->bytes, .still = true);
}

static void areas(Vivid *ui, VividId parent, const State *s) {
    ScrollArea(.key = "area", .width = 200, .height = 100, .bars = s->bars, .focusable = true)
        for (int i = 0; i < (s->shrink ? 2 : 50); ++i)
            Column(.id = vivid_indexkey(1, (uint64_t)i + 1), .height = 20, .rigid = true);
    ScrollArea(.key = "across", .width = 200, .height = 40, .horizontal = true, .focusable = true)
        for (int i = 0; i < 20; ++i) Column(.width = 50, .rigid = true);
    ScrollArea(.key = "both", .width = 200, .height = 100, .both = true) Column(.width = 500,
        .height = 500, .rigid = true);
    ScrollArea(.key = "limited", .width = 200, .max_height = 60) Column(.height = 10, .rigid = true);
    ScrollArea(.key = "bare", .width = 200, .height = 50, .bars = VV_BARS_HIDDEN) Column(.height = 500,
        .rigid = true);
}

static void loads(Vivid *ui, VividId parent, const State *s);

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    Column(.width = 400, .gap = 8, .padding = 10, .align = VV_STRETCH) {
        if (s->part == 0) boxes(ui, parent);
        if (s->part == 1) moving(ui, parent, s);
        if (s->part == 2)
            Scroll(.height = 600, .keep_scroll = true, .key = "page", .gap = 8,
                .align = VV_START) pictures(ui, parent, s);
        if (s->part == 3) areas(ui, parent, s);
        if (s->part == 5)
            Scroll(.height = 1000, .keep_scroll = true, .key = "loads",
                .align = VV_START) loads(ui, parent, s);
        if (s->part == 4) { Skeleton(.key = "bone"); Skeleton(.key = "disc", .circle = 30); }
    }
}

static bool update(void *data, VividEvent e) {
    State *s = data;
    switch (e.action) {
        case SPOIL: if (e.kind != VV_CHANGE) return false; s->changes++; s->open = e.value > 0; return true;
        case SLIDE: if (e.kind != VV_CHANGE) return false; s->changes++; s->slide = e.index; return true;
        case FOLD: if (e.kind != VV_CHANGE) return false;
        s->changes++;
        s->collapsed = e.value <= 0;
        return true;
        case ACT: if (e.kind != VV_PRESS) return false; s->presses++; return true;
        default: return false;
    }
}

static double now;
static void frame(Vivid *ui) { vivid_frame(ui, 420, 1500, 1, now += 0.016); }
static void settle(Vivid *ui) { for (int i = 0; i < 60; ++i) frame(ui); }
static bool idle(Vivid *ui) { settle(ui); return !vivid_changed(ui) && !isfinite(vivid_deadline(ui)); }
static void key(Vivid *ui, VividKeyboardKey k) { vivid_keyboard(ui, k, 0); frame(ui); }
static VividRect part(const Vivid *ui, const char *key, const char *name) {
    VividRect r = {-1, -1, -1, -1};
    vivid_rect(ui, vivid_subkey(vivid_key(key), name), &r);
    return r;
}

static void press(Vivid *ui, VividRect r) {
    for (int down = 1; down >= 0; --down) {
        vivid_pointer(ui, r.x + r.w / 2, r.y + r.h / 2, down);
        frame(ui);
    }
}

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

static void check_boxes(Vivid *ui, State *s) {
    CHECK(idle(ui));
    const VividRect card = rect_of(ui, "card"), first = rect_of(ui, "first"), last = rect_of(ui, "last");
    NEAR(first.x, card.x); NEAR(first.y, card.y); NEAR(first.w, card.w);
    NEAR(last.y + last.h, card.y + card.h);
    NEAR(rect_of(ui, "words").x, card.x + 20);
    NEAR(rect_of(ui, "end").x, card.x + 20);
    NEAR(rect_of(ui, "alone").w, 400);
    NEAR(rect_of(ui, "rule").h, 1); NEAR(rect_of(ui, "rule").w, 380); NEAR(rect_of(ui, "named").w, 380);
    NEAR(rect_of(ui, "tall").w, 1); NEAR(rect_of(ui, "tall").h, 24); NEAR(rect_of(ui, "both").h, 24);
    NEAR(rect_of(ui, "count").w, 20);
    CHECK(shows(ui, "\"128\"") && !shows(ui, "\"9\"") && !shows(ui, "Never"));
    NEAR(rect_of(ui, "themeicon").w, 52); NEAR(rect_of(ui, "unknown").w, 28);
    const VividRect under = rect_of(ui, "dot");
    press(ui, (VividRect){under.x + under.w - 3, under.y + 1, 2, 2});
    CHECK(s->presses == 1);
    CHECK(shows(ui, "Version 1.2") && shows(ui, "Development build\"") && shows(ui, "Released 2026-01-02\""));

    const VividRect panel = rect_of(ui, "panel"), act = rect_of(ui, "act"), foot = rect_of(ui, "foot"),
        inside = rect_of(ui, "inside");
    CHECK(act.y < inside.y && inside.y < foot.y && act.x > panel.x + panel.w / 2 &&
        foot.y + foot.h < panel.y + panel.h);
    CHECK(rect_of(ui, "bareact").y > rect_of(ui, "bare").y);
    const VividRect owned = rect_of(ui, "owned"), face = rect_of(ui, "face"), bare = rect_of(ui, "iconbare"),
        alone = rect_of(ui, "bareface");
    CHECK(face.w == 60 && face.h == 50 && face.y > owned.y && face.x > owned.x + 20 &&
        face.x + face.w < owned.x + owned.w / 2);
    CHECK(alone.w == 60 && alone.x > bare.x && alone.y > bare.y && alone.y + alone.h < bare.y + bare.h);
    CHECK(rect_of(ui, "owned").h > rect_of(ui, "empty").h + 15);
    const VividId empty = vv_lookup(ui, vivid_key("empty"));
    VividId title = empty;
    while (title < ui->count &&
            !(ui->nodes[title].desc.text && !strcmp(ui->nodes[title].desc.text, "Own icon")))
        title++;
    NEAR(ui->nodes[title].rect.x, ui->nodes[empty].rect.x + vivid_theme(ui)->spacing[3]);
    CHECK(vivid_activate(ui, "Collapse"));
    CHECK(s->collapsed && s->changes == 1);
    frame(ui); frame(ui); frame(ui);
    const float middle = rect_of(ui, "panel").h;
    CHECK(idle(ui));
    const float closed = rect_of(ui, "panel").h;
    CHECK(middle < panel.h && closed < middle && closed < 80);
    CHECK(vivid_activate(ui, "act") && !vivid_activate(ui, "inside") && !vivid_focus(ui, "foot"));
    CHECK(vivid_activate(ui, "Expand") && !s->collapsed && idle(ui));
    NEAR(rect_of(ui, "panel").h, panel.h);
    CHECK(vivid_activate(ui, "inside"));
}

static void check_moving(Vivid *ui, State *s) {
    s->changes = 0;
    s->slides = 3;
    CHECK(idle(ui));
    NEAR(part(ui, "long", "fold").h, 50);
    CHECK(part(ui, "short", "toggle").w < 0);
    CHECK(vivid_activate(ui, "Show more") && s->open && s->changes == 1);
    frame(ui); frame(ui); frame(ui);
    const float middle = part(ui, "long", "fold").h;
    CHECK(middle > 51 && middle < 299 && idle(ui));
    NEAR(part(ui, "long", "fold").h, 300);
    CHECK(vivid_activate(ui, "Hide") && !s->open && idle(ui));
    s->shrink = true;
    CHECK(idle(ui) && part(ui, "long", "toggle").w < 0);
    s->shrink = false;
    CHECK(idle(ui) && part(ui, "long", "toggle").w > 0);

    s->changes = 0;
    press(ui, part(ui, "deck", "next"));
    CHECK(s->slide == 1 && s->changes == 1 && vivid_changed(ui) && idle(ui) && shows(ui, "Slide number 1"));
    press(ui, part(ui, "deck", "previous"));
    press(ui, part(ui, "deck", "previous"));
    CHECK(s->slide == 2);
    VividRect dot = {0};
    CHECK(vivid_rect(ui, vivid_indexkey(vivid_key("deck"), 0), &dot) && dot.w >= 24 && dot.h >= 24);
    press(ui, dot);
    CHECK(s->slide == 0 && vivid_focus_key(ui, vivid_subkey(vivid_key("deck"), "stage")));
    key(ui, VV_RIGHT); CHECK(s->slide == 1);
    key(ui, VV_END); CHECK(s->slide == 2);
    key(ui, VV_RIGHT); CHECK(s->slide == 0);
    key(ui, VV_LEFT); CHECK(s->slide == 2);
    key(ui, VV_HOME); CHECK(s->slide == 0);
    s->shrink = true;
    frame(ui);
    s->changes = 0;
    key(ui, VV_LEFT);
    CHECK(s->slide == 0 && !s->changes && part(ui, "deck", "previous").w < 0);
    s->shrink = false;

    s->every = 2;
    settle(ui);
    CHECK(!isfinite(vivid_deadline(ui)));
    vivid_blur(ui);
    vivid_pointer(ui, 1, 1400, -1);
    settle(ui);
    CHECK(vivid_deadline(ui) < now + 2 && s->slide == 0);
    now = vivid_deadline(ui);
    frame(ui);
    CHECK(s->slide == 1);
    settle(ui);
    const VividRect stage = part(ui, "deck", "stage");
    vivid_pointer(ui, stage.x + 100, stage.y + 50, -1);
    settle(ui);
    now += 10;
    CHECK(idle(ui) && s->slide == 1);
    vivid_pointer(ui, 1, 1400, -1);
    ui->hub->reduced_motion = true;
    CHECK(idle(ui));
    ui->hub->reduced_motion = false;
    s->every = 0;
    static const int64_t counts[] = {0, 1, -5, 40};
    for (unsigned i = 0; i < 4; ++i) {
        s->slides = counts[i];
        s->slide = i ? 999 : -7;
        CHECK(idle(ui) && (part(ui, "deck", "next").w > 0) == (counts[i] == 40));
    }
    CHECK(shows(ui, "40 / 40"));
    s->slide = s->slides = 0;
}

#include "surface/picture.h"
#include "surface/load.h"
#include "surface/scroll.h"

static void check_skeleton(Vivid *ui) {
    frame(ui);
    frame(ui);
    NEAR(rect_of(ui, "bone").w, 380); NEAR(rect_of(ui, "bone").h, 16); NEAR(rect_of(ui, "disc").w, 30);
    CHECK(!vivid_changed(ui) && vivid_deadline(ui) > now + 0.02 && vivid_deadline(ui) < now + 0.05);
    ui->hub->reduced_motion = true;
    CHECK(idle(ui));
    ui->hub->reduced_motion = false;
}

int main(void) {
    State s = {.slides = 3};
    const VividApp app = {.view = view, .update = update};
    Vivid *ui = vivid_create(&app, &s);
    frame(ui);
    check_boxes(ui, &s);
    s.part = 1;
    check_moving(ui, &s);
    s.part = 2;
    check_pictures(ui, &s);
    s.part = 3;
    check_areas(ui, &s);
    s.part = 4;
    check_skeleton(ui);
    s.part = 5;
    char folder[256], path[300];
    CHECK(temp_folder(folder, sizeof(folder)));
    snprintf(path, sizeof(path), "%s/picture", folder);
    check_loads(ui, &s, path);
    remove(path);
    rmdir(folder);
    CHECK(!vivid_stats(ui).overflow);
    vivid_destroy(ui);
    return REPORT("Surfaces");
}
