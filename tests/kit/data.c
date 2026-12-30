#include "../check.h"
#include "../../src/internal.h"

#include <vivid/kit.h>
#include <math.h>

static void (*scene)(Vivid *ui, VividId parent);
static VividEvent last;
static unsigned sent[VV_EVENT_KINDS];
static double now;

static void view(Vivid *ui, const void *state) {
    (void)state;
    Column(.width = VV_FILL, .height = VV_FILL, .align = VV_STRETCH) if (scene) scene(ui, parent);
}

static bool update(void *state, VividEvent e);

static void frame(Vivid *ui) { vivid_frame(ui, 400, 500, 1, now += 0.016); }
static void settle(Vivid *ui) { for (int i = 0; i < 4; ++i) frame(ui); }
static void stage(Vivid *ui, void (*next)(Vivid *, VividId)) {
    scene = NULL;
    vivid_blur(ui);
    frame(ui);
    scene = next;
    settle(ui);
    memset(sent, 0, sizeof(sent));
    last = (VividEvent){0};
}

static void down(Vivid *ui, float x, float y, unsigned modifiers) {
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = x, .y = y, .button = VV_PRIMARY,
        .modifiers = modifiers, .clicks = 1});
    frame(ui);
}

static void up(Vivid *ui, float x, float y) { vivid_pointer(ui, x, y, 0); frame(ui); }
static void move(Vivid *ui, float x, float y) { vivid_pointer(ui, x, y, -1); frame(ui); }
static void click(Vivid *ui, float x, float y) { down(ui, x, y, 0); up(ui, x, y); }
static void wheel(Vivid *ui, float x, float y, float dy) { vivid_wheel(ui, x, y, dy); frame(ui); }

static void key(Vivid *ui, VividKeyboardKey k, unsigned modifiers) {
    vivid_keyboard(ui, k, modifiers);
    frame(ui);
}

static bool idle(const Vivid *ui) { return !vivid_changed(ui) && !isfinite(vivid_deadline(ui)); }

enum { LIST = 1 };
static VividEditor *editor;
static struct {
    size_t count, base;
    unsigned built;
    size_t lowest, highest;
    float height, row_height, most;
    bool varied, follow, bottom, named, editors;
} roll;

static float tall(size_t name) { return 20 + (float)(name * 7919 % 5) * 12; }
static uint64_t name_of(size_t i, void *data) { (void)data; return roll.base + i; }
static void roll_row(Vivid *ui, VividId parent, size_t i, void *data) {
    CHECK(data == &roll);
    roll.built++;
    if (i < roll.lowest) roll.lowest = i;
    if (i > roll.highest) roll.highest = i;
    const size_t name = roll.base + i;
    Column(.id = vivid_indexkey(99, name), .height = roll.varied ? tall(name) : 24, .rigid = true) {
        if (roll.editors)
            Textbox(NULL, .key = vivid_format(ui, "edit%zu", name), .editor = name == 2 ? editor : NULL,
                .width = 80, .height = 20);
        else Text(vivid_format(ui, "Row %zu", name), .font_size = 12);
    }
}

static void roll_scene(Vivid *ui, VividId parent) {
    roll.built = 0;
    roll.lowest = SIZE_MAX;
    roll.highest = 0;
    VirtualList(.key = "list", .count = roll.count, .row = roll_row, .data = &roll, .height = roll.height,
        .max_height = roll.most, .varied = roll.varied, .follow = roll.follow, .bottom = roll.bottom,
        .row_height = roll.row_height, .identify = roll.named ? name_of : NULL, .action = LIST);
}

static VividRect row_rect(Vivid *ui, size_t name) {
    VividRect r = {-1, -1, -1, -1};
    vivid_rect(ui, vivid_indexkey(99, name), &r);
    return r;
}

static void uniform(Vivid *ui) {
    memset(&roll, 0, sizeof(roll));
    roll.count = 1000000;
    roll.height = 240;
    stage(ui, roll_scene);
    CHECK(idle(ui));
    CHECK(roll.lowest == 0 && roll.highest <= 13);
    CHECK(roll.built <= 14);
    NEAR(row_rect(ui, 3).y, 72);
    NEAR(row_rect(ui, 3).w, 400);
    wheel(ui, 100, 100, 60);
    NEAR(row_rect(ui, 3).y, 12);
    CHECK(sent[VV_WHEEL] == 1 && last.index == 2);
    VividListView v = vivid_virtuallist_view(ui, vivid_key("list"));
    CHECK(v.first == 2 && v.count == 11 && !v.end);
    NEAR(v.offset, 60);
    NEAR(v.limit, 24e6 - 240);

    vivid_virtuallist_show(ui, vivid_key("list"), 700001, VV_SHOW_TOP);
    frame(ui);
    NEAR(row_rect(ui, 700001).y, 0);
    NEAR(row_rect(ui, 700004).y, 72);
    CHECK(roll.built <= 17);
    vivid_virtuallist_show(ui, vivid_key("list"), 700005, VV_SHOW_NEAREST);
    frame(ui);
    NEAR(row_rect(ui, 700001).y, 0);
    vivid_virtuallist_show(ui, vivid_key("list"), 700011, VV_SHOW_NEAREST);
    frame(ui);
    NEAR(row_rect(ui, 700011).y, 216);
    vivid_virtuallist_show(ui, vivid_key("list"), 500, VV_SHOW_CENTER);
    frame(ui);
    NEAR(row_rect(ui, 500).y, 108);
    vivid_virtuallist_show(ui, vivid_key("list"), SIZE_MAX, VV_SHOW_BOTTOM);
    frame(ui);
    NEAR(row_rect(ui, 999999).y, 216);
    CHECK(vivid_virtuallist_view(ui, vivid_key("list")).end && roll.highest == 999999);
    CHECK(idle(ui) || (frame(ui), idle(ui)));

    vivid_focus(ui, "list");
    key(ui, VV_HOME, 0);
    NEAR(row_rect(ui, 0).y, 0);
    key(ui, VV_PAGE_DOWN, 0);
    NEAR(row_rect(ui, 9).y, 0);
    key(ui, VV_DOWN, 0);
    NEAR(row_rect(ui, 10).y, -16);
    key(ui, VV_END, 0);
    NEAR(row_rect(ui, 999999).y, 216);
    CHECK(!vivid_keyboard(ui, VV_DOWN, 0) || !vivid_changed(ui));

    down(ui, 394, 120, 0);
    v = vivid_virtuallist_view(ui, vivid_key("list"));
    CHECK(fabs(v.offset / v.limit - 0.5) < 0.02);
    move(ui, 394, 400);
    CHECK(vivid_virtuallist_view(ui, vivid_key("list")).end);
    move(ui, 394, -100);
    CHECK(vivid_virtuallist_view(ui, vivid_key("list")).offset < 0.01);
    up(ui, 394, -100);

    vivid_virtuallist_show(ui, vivid_key("list"), 900000, VV_SHOW_TOP);
    frame(ui);
    roll.count = 20;
    frame(ui);
    NEAR(row_rect(ui, 19).y, 216);
    roll.count = 0;
    settle(ui);
    CHECK(!roll.built && idle(ui));
    roll.count = 3;
    settle(ui);
    NEAR(row_rect(ui, 0).y, 0);
    wheel(ui, 100, 100, 50);
    NEAR(row_rect(ui, 0).y, 0);
    roll.height = 0;
    roll.most = 200;
    settle(ui);
    NEAR(rect_of(ui, "list").h, 72);
    CHECK(idle(ui));
    roll.count = 100;
    settle(ui);
    NEAR(rect_of(ui, "list").h, 200);
}

/* The quickest of several runs has the least noise from other programs. */
static double cost(Vivid *ui, size_t count) {
    enum { RUNS = 12, FRAMES = 400 };
    roll.count = count;
    vivid_virtuallist_show(ui, vivid_key("list"), count / 2, VV_SHOW_TOP);
    settle(ui);
    double best = INFINITY;
    for (int run = 0; run < RUNS; ++run) {
        double sum = 0;
        for (int i = 0; i < FRAMES; ++i) {
            wheel(ui, 100, 100, i % 2 ? 40 : -40);
            sum += vivid_stats(ui).build_time;
        }
        best = fmin(best, sum / FRAMES);
    }
    return best;
}

static void speed(Vivid *ui) {
    memset(&roll, 0, sizeof(roll));
    roll.height = 400;
    roll.count = 100;
    stage(ui, roll_scene);
    const double few = cost(ui, 100);
    const unsigned rows = roll.built;
    const double many = cost(ui, 1000000);
    printf("VirtualList: %.2f us for 100 rows, %.2f us for 1,000,000\n", few * 1e6, many * 1e6);
    CHECK(roll.built == rows);
    CHECK(many < few * 1.3 + 1e-6);
}

static void varied(Vivid *ui) {
    memset(&roll, 0, sizeof(roll));
    roll.count = 5000;
    roll.height = 300;
    roll.varied = roll.named = true;
    stage(ui, roll_scene);
    CHECK(idle(ui) && roll.lowest == 0);
    float y = 0;
    for (size_t i = 0; i < 6; ++i) {
        NEAR(row_rect(ui, i).y, y);
        NEAR(row_rect(ui, i).h, tall(i));
        y += tall(i);
    }
    vivid_virtuallist_show(ui, vivid_key("list"), 3000, VV_SHOW_TOP);
    frame(ui);
    NEAR(row_rect(ui, 3000).y, 0);
    CHECK(roll.built < 60);
    vivid_virtuallist_show(ui, vivid_key("list"), 2000, VV_SHOW_CENTER);
    frame(ui);
    NEAR(row_rect(ui, 2000).y + tall(2000) / 2, 150);
    vivid_virtuallist_show(ui, vivid_key("list"), 4999, VV_SHOW_NEAREST);
    frame(ui);
    NEAR(row_rect(ui, 4999).y + tall(4999), 300);
    const float before = row_rect(ui, 4999).y;
    wheel(ui, 100, 100, -30);
    NEAR(row_rect(ui, 4999).y, before + 30);
    for (int i = 0; i < 40; ++i) wheel(ui, 100, 100, -45);
    size_t top = vivid_virtuallist_view(ui, vivid_key("list")).first;
    CHECK(top > 4000 && top < 4990);

    vivid_virtuallist_show(ui, vivid_key("list"), 1000, VV_SHOW_TOP);
    frame(ui);
    wheel(ui, 100, 100, 7);
    const float still = row_rect(ui, 1002).y;
    roll.base += 0;
    roll.count += 40;
    roll.base -= 40;
    settle(ui);
    NEAR(row_rect(ui, 1002).y, still);
    CHECK(vivid_virtuallist_view(ui, vivid_key("list")).first >= 1039);
    roll.count -= 540;
    roll.base += 540;
    settle(ui);
    NEAR(row_rect(ui, 1002).y, still);
    CHECK(!vivid_stats(ui).overflow);
}

static void tail(Vivid *ui) {
    memset(&roll, 0, sizeof(roll));
    roll.count = 200;
    roll.height = 300;
    roll.varied = roll.named = roll.follow = true;
    stage(ui, roll_scene);
    NEAR(row_rect(ui, 199).y + tall(199), 300);
    for (int i = 0; i < 5; ++i) {
        roll.count++;
        frame(ui);
        const size_t end = roll.count - 1;
        NEAR(row_rect(ui, end).y + tall(end), 300);
    }
    wheel(ui, 100, 100, -100);
    const float held = row_rect(ui, 200).y;
    roll.count += 5;
    settle(ui);
    NEAR(row_rect(ui, 200).y, held);
    wheel(ui, 100, 100, 5000);
    CHECK(vivid_virtuallist_view(ui, vivid_key("list")).end);
    roll.count++;
    settle(ui);
    NEAR(row_rect(ui, roll.count - 1).y + tall(roll.count - 1), 300);
    roll.base += 50;
    roll.count -= 50;
    settle(ui);
    const size_t end = roll.base + roll.count - 1;
    NEAR(row_rect(ui, end).y + tall(end), 300);
    roll.bottom = true;
    roll.base = 0;
    roll.count = 2;
    settle(ui);
    NEAR(row_rect(ui, 1).y + tall(1), 300);
    CHECK(idle(ui));
}

static void focus_kept(Vivid *ui) {
    editor = vivid_editor((VividEditorOptions){0});
    memset(&roll, 0, sizeof(roll));
    roll.count = 1000;
    roll.height = 240;
    roll.editors = true;
    stage(ui, roll_scene);
    vivid_focus(ui, "edit2");
    frame(ui);
    wheel(ui, 100, 100, 4000);
    CHECK(vivid_focused(ui, "edit2") && row_rect(ui, 2).y < 0);
    CHECK(vivid_text(ui, "ok"));
    frame(ui);
    CHECK(!strcmp(vivid_editor_text(editor), "ok"));
    wheel(ui, 100, 100, -4000);
    CHECK(vivid_focused(ui, "edit2") && row_rect(ui, 2).y >= 0);
    vivid_blur(ui);
    settle(ui);
    CHECK(idle(ui));
    scene = NULL;
    frame(ui);
    vivid_editor_free(editor);
}

static VividKey part(const char *key, const char *name, uint64_t index) {
    return vivid_indexkey(vivid_subkey(vivid_key(key), name), index);
}

static VividRect at(const Vivid *ui, VividKey id) {
    VividRect r = {-1, -1, -1, -1};
    vivid_rect(ui, id, &r);
    return r;
}

static void click_at(Vivid *ui, VividKey id, unsigned modifiers) {
    const VividRect r = at(ui, id);
    CHECK(r.w > 0);
    down(ui, r.x + r.w / 2, r.y + r.h / 2, modifiers);
    up(ui, r.x + r.w / 2, r.y + r.h / 2);
}

static void forget(void) { memset(sent, 0, sizeof(sent)); last = (VividEvent){0}; }

static void sets(void) {
    enum { SIZE = 90 };
    bool plain[SIZE] = {0};
    VividRows rows = {0};
    unsigned seed = 7;
    for (int round = 0; round < 3000; ++round) {
        seed = seed * 1103515245u + 12345u;
        const size_t first = seed / 65536 % SIZE, end = first + seed / 7 % 9;
        const bool on = seed / 1024 % 5 > 1;
        CHECK(vivid_rows_set(&rows, first, end < SIZE ? end : SIZE, on));
        for (size_t i = first; i < end && i < SIZE; ++i) plain[i] = on;
        size_t count = 0;
        bool same = true, apart = true;
        for (size_t i = 0; i < SIZE; ++i) { same &= vivid_rows_has(&rows, i) == plain[i]; count += plain[i]; }
        for (size_t i = 0; i < rows.count; ++i)
            apart &= rows.ranges[i].first < rows.ranges[i].end &&
                (!i || rows.ranges[i - 1].end < rows.ranges[i].first);
        CHECK(same && apart && vivid_rows_count(&rows) == count);
        size_t next = SIZE_MAX, expect = first;
        while (expect < SIZE && !plain[expect]) expect++;
        CHECK(vivid_rows_next(&rows, first, &next) == (expect < SIZE) && (expect == SIZE || next == expect));
    }
    vivid_rows_free(&rows);
    CHECK(vivid_rows_set(&rows, 0, SIZE_MAX, true) && rows.count == 1 && vivid_rows_has(&rows, SIZE_MAX - 1));
    CHECK(vivid_rows_set(&rows, 1000000, SIZE_MAX, false) && vivid_rows_count(&rows) == 1000000);
    CHECK(vivid_rows_set(&rows, 5, 5, false) && vivid_rows_set(&rows, 6, 5, false) && rows.count == 1);
    vivid_rows_free(&rows);
    CHECK(!vivid_rows_has(&rows, 0) && !vivid_rows_has(NULL, 0) && !vivid_rows_next(NULL, 0, NULL));

    VividKeys keys = {0};
    for (VividKey k = 100; k; --k) CHECK(vivid_keys_set(&keys, k * 7, true));
    CHECK(keys.count == 100 && vivid_keys_has(&keys, 70) && !vivid_keys_has(&keys, 71));
    CHECK(vivid_keys_set(&keys, 70, true) && keys.count == 100);
    CHECK(vivid_keys_set(&keys, 70, false) && !vivid_keys_has(&keys, 70) && keys.count == 99);
    CHECK(vivid_keys_set(&keys, 70, false) && keys.count == 99);
    vivid_keys_free(&keys);

    int items[] = {0, 1, 2, 3, 4};
    vivid_reorder(items, 5, sizeof(int), 1, 3);
    CHECK(items[1] == 2 && items[2] == 3 && items[3] == 1 && items[4] == 4);
    vivid_reorder(items, 5, sizeof(int), 3, 1);
    CHECK(items[1] == 1 && items[2] == 2 && items[3] == 3);
    vivid_reorder(items, 5, sizeof(int), 5, 0);
    vivid_reorder(items, 5, sizeof(int), 0, 5);
    vivid_reorder(NULL, 5, sizeof(int), 0, 1);
    CHECK(items[0] == 0 && items[4] == 4);
    static char wide[3][700];
    for (int i = 0; i < 3; ++i) memset(wide[i], 'a' + i, sizeof(wide[i]));
    vivid_reorder(wide, 3, sizeof(wide[0]), 0, 2);
    CHECK(wide[0][0] == 'b' && wide[1][699] == 'c' && wide[2][0] == 'a' &&
        wide[2][699] == 'a' && wide[2][300] == 'a');
}

static bool many, opened, locked, bodies[3];
static void accordion_scene(Vivid *ui, VividId parent) {
    static const char *const names[] = {"One", "Two", "Three"};
    memset(bodies, 0, sizeof(bodies));
    Accordion(.key = "group", .multiple = many) for (int i = 0; i < 3; ++i)
        AccordionItem(names[i], .key = names[i], .open = i == 1 && opened, .disabled = i == 2 && locked,
                .action = 2, .index = i) {
            bodies[i] = true;
            Text("Body", .key = "body");
        }
}

static void accordion(Vivid *ui) {
    many = locked = false;
    opened = true;
    stage(ui, accordion_scene);
    CHECK(!bodies[0] && bodies[1] && !bodies[2] && idle(ui));
    click_at(ui, vivid_key("One"), 0);
    CHECK(bodies[0] && !bodies[1]);
    CHECK(sent[VV_CHANGE] == 1 && last.index == 0 && last.value == 1);
    click_at(ui, vivid_key("One"), 0);
    CHECK(!bodies[0] && !bodies[1] && last.value == 0);
    vivid_focus(ui, "One");
    key(ui, VV_DOWN, 0);
    CHECK(vivid_focused(ui, "Two"));
    key(ui, VV_END, 0);
    CHECK(vivid_focused(ui, "Three"));
    key(ui, VV_DOWN, 0);
    CHECK(vivid_focused(ui, "Three"));
    key(ui, VV_HOME, 0);
    CHECK(vivid_focused(ui, "One"));
    key(ui, VV_ENTER, 0);
    CHECK(bodies[0]);
    opened = false;
    frame(ui);
    CHECK(bodies[0]);
    opened = true;
    settle(ui);
    CHECK(!bodies[0] && bodies[1]);
    many = locked = true;
    stage(ui, accordion_scene);
    click_at(ui, vivid_key("One"), 0);
    CHECK(bodies[0] && bodies[1]);
    click_at(ui, vivid_key("Three"), 0);
    CHECK(!bodies[2] && sent[VV_CHANGE] == 1);
    vivid_focus(ui, "One");
    key(ui, VV_END, 0);
    CHECK(vivid_focused(ui, "Two"));
}

static bool has_text(const Vivid *ui, const char *text) {
    FILE *f = tmpfile();
    if (!f) return false;
    vivid_tree(ui, f);
    const long size = ftell(f);
    char *all = calloc(1, (size_t)size + 1);
    rewind(f);
    const bool read = all && fread(all, 1, (size_t)size, f) == (size_t)size;
    char quoted[128];
    snprintf(quoted, sizeof(quoted), "\"label\":\"%s\"", text);
    const bool found = read && strstr(all, quoted);
    free(all);
    fclose(f);
    return found;
}

static void show_scene(Vivid *ui, VividId parent) {
    static const VividAvatar team[] = {{.name = "Ada"}, {.name = "Grace"}, {.name = "Alan"}, {.name = "Ken"}};
    static const VividOption items[] = {{.label = "Plain"}, {.label = "Grouped", .group = "Heads",
        .detail = "More", .disabled = true}};
    static const VividMoment moments[] = {{.title = "First", .time = "Now"},
        {.title = "Second", .note = "Later"}};
    Row() {
        Avatar("  ada   byron lovelace ", .key = "ada");
        Avatar("\xC3\xA9lodie", .size = VV_XS, .key = "small");
        Avatar("Q", .initials = "zz", .size = VV_XL, .key = "large");
        Avatar(NULL, .key = "nobody");
        Avatar("(...)", .key = "odd");
    }
    Row() {
        AvatarGroup(.key = "team", .avatars = team, .count = 4, .limit = 2, .total = 10);
        AvatarGroup(.key = "none");
    }
    List(.items = items, .count = 2, .ordered = true, .start = 9);
    List(.count = 5);
    Timeline(.items = moments, .count = 2, .active = -1);
    Timeline(.count = 3);
}

static void shows(Vivid *ui) {
    stage(ui, show_scene);
    CHECK(has_text(ui, "AL") && has_text(ui, "\xC3\x89") && has_text(ui, "zz") && !has_text(ui, "("));
    NEAR(rect_of(ui, "ada").w, 38);
    NEAR(rect_of(ui, "small").w, 16);
    NEAR(rect_of(ui, "large").h, 84);
    CHECK(has_text(ui, "+8") && has_text(ui, "10 people") && has_text(ui, "0 people"));
    NEAR(rect_of(ui, "team").w, 42 * 3 - 2 * 11);
    CHECK(has_text(ui, "9.") && has_text(ui, "10.") && has_text(ui, "Heads") && has_text(ui, "More"));
    CHECK(has_text(ui, "First") && has_text(ui, "Later") && idle(ui));
}

static int64_t tab;
static bool upright, by_hand, mirror;
static VividTab tab_items[6];
static size_t tab_count;
static void tabs_scene(Vivid *ui, VividId parent) {
    Tabs(.key = "tabs", .tabs = tab_items, .count = tab_count, .active = tab, .vertical = upright,
        .manual = by_hand, .action = 3, .width = 300)
        Text("Panel", .key = "panel");
}

static void tabs(Vivid *ui) {
    static const char *const names[] = {"First tab", "Second tab", "Third tab", "Fourth tab",
        "Fifth tab", "Sixth tab"};
    for (int i = 0; i < 6; ++i) tab_items[i] = (VividTab){.label = names[i], .disabled = i == 1};
    tab = 0;
    tab_count = 3;
    upright = by_hand = false;
    mirror = true;
    stage(ui, tabs_scene);
    CHECK(idle(ui) && rect_of(ui, "panel").y > at(ui, part("tabs", "tab", 0)).y + 20);
    click_at(ui, part("tabs", "tab", 2), 0);
    CHECK(tab == 2 && sent[VV_CHANGE] == 1 && last.index == 2);
    click_at(ui, part("tabs", "tab", 2), 0);
    click_at(ui, part("tabs", "tab", 1), 0);
    CHECK(sent[VV_CHANGE] == 1);
    vivid_focus_key(ui, part("tabs", "tab", 2));
    key(ui, VV_LEFT, 0);
    CHECK(tab == 0 && vivid_key_focused(ui, part("tabs", "tab", 0)));
    key(ui, VV_LEFT, 0);
    CHECK(tab == 2);
    key(ui, VV_HOME, 0);
    CHECK(tab == 0);
    key(ui, VV_END, 0);
    CHECK(tab == 2);
    vivid_focus_move(ui, false);
    CHECK(!vivid_key_focused(ui, part("tabs", "tab", 0)) || tab_count == 1);
    by_hand = true;
    frame(ui);
    vivid_focus_key(ui, part("tabs", "tab", 2));
    key(ui, VV_RIGHT, 0);
    CHECK(tab == 2 && vivid_key_focused(ui, part("tabs", "tab", 0)));
    key(ui, VV_ENTER, 0);
    CHECK(tab == 0);
    tab_count = 6;
    tab = 5;
    settle(ui);
    const VividRect six = at(ui, part("tabs", "tab", 5));
    CHECK(six.x + six.w <= 301 && six.x > 0 && idle(ui));
    upright = true;
    by_hand = false;
    tab = 0;
    settle(ui);
    CHECK(rect_of(ui, "panel").x > at(ui, part("tabs", "tab", 0)).w);
    vivid_focus_key(ui, part("tabs", "tab", 0));
    key(ui, VV_DOWN, 0);
    CHECK(tab == 2);
    tab = 77;
    tab_count = 0;
    settle(ui);
    CHECK(idle(ui));
}

static size_t bar_count;
static bool bar_locked;
static void bar_scene(Vivid *ui, VividId parent) {
    TabBar(.key = "bar", .tabs = tab_items, .count = bar_count, .active = tab, .action = 4, .width = 380,
        .no_reorder = bar_locked, .no_close = bar_locked);
}

static void bar(Vivid *ui) {
    static const char *const names[] = {"A", "B", "C", "D long name", "E long name", "F long name"};
    for (int i = 0; i < 6; ++i) tab_items[i] = (VividTab){.label = names[i], .fixed = i == 0};
    tab = 1;
    bar_count = 3;
    bar_locked = false;
    stage(ui, bar_scene);
    click_at(ui, part("bar", "tab", 0), 0);
    CHECK(tab == 0 && idle(ui));
    const VividRect b = at(ui, part("bar", "tab", 1));
    move(ui, b.x + 5, b.y + 5);
    const VividRect x = at(ui, vivid_subkey(part("bar", "tab", 1), "close"));
    CHECK(x.w > 10);
    click(ui, x.x + 5, x.y + 5);
    CHECK(sent[VV_DISMISS] == 1 && last.index == 1 && tab == 0);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = b.x + 5, .y = b.y + 5, .button = VV_MIDDLE});
    CHECK(sent[VV_DISMISS] == 2);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = 5, .y = b.y + 5, .button = VV_MIDDLE});
    CHECK(sent[VV_DISMISS] == 2);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = b.x + 5, .y = b.y + 5,
        .button = VV_SECONDARY});
    CHECK(sent[VV_MENU] == 1 && last.index == 1);
    click_at(ui, vivid_subkey(vivid_key("bar"), "add"), 0);
    CHECK(sent[VV_PRESS] == 1);
    const VividRect c = at(ui, part("bar", "tab", 2));
    down(ui, 6, 10, 0);
    move(ui, 60, 10);
    move(ui, c.x + c.w - 2, 10);
    CHECK(!strncmp(vivid_dragging(ui, NULL, NULL, NULL), "vvtab", 5));
    up(ui, c.x + c.w - 2, 10);
    CHECK(sent[VV_DROP] == 1 && last.index == 0 && last.value == 2);
    settle(ui);
    CHECK(idle(ui));
    vivid_focus_key(ui, part("bar", "tab", 0));
    key(ui, VV_RIGHT, VV_ALT);
    CHECK(sent[VV_DROP] == 2 && last.index == 0 && last.value == 1 &&
        vivid_key_focused(ui, part("bar", "tab", 1)));
    key(ui, VV_DELETE, 0);
    CHECK(sent[VV_DISMISS] == 3 && last.index == 1);
    CHECK(at(ui, vivid_subkey(vivid_key("bar"), "more")).w < 0);
    bar_count = 6;
    settle(ui);
    CHECK(idle(ui) && at(ui, vivid_subkey(vivid_key("bar"), "more")).w > 0);
    click_at(ui, vivid_subkey(vivid_key("bar"), "more"), 0);
    settle(ui);
    key(ui, VV_END, 0);
    key(ui, VV_ENTER, 0);
    settle(ui);
    CHECK(tab == 5 && at(ui, part("bar", "tab", 5)).x > 0 && at(ui, part("bar", "tab", 5)).x < 380);
    for (tab = 0; tab < 6; ++tab) {
        settle(ui);
        const VividRect one = at(ui, part("bar", "tab", (uint64_t)tab)),
            view_ = at(ui, vivid_subkey(vivid_key("bar"), "strip"));
        CHECK(one.x >= view_.x - 0.5f && one.x + one.w <= view_.x + view_.w + 0.5f);
    }
    bar_count = 3;
    tab = 2;
    settle(ui);
    bar_count = 6;
    tab = 5;
    frame(ui);
    CHECK(vivid_changed(ui));
    while (vivid_changed(ui)) frame(ui);
    CHECK(at(ui, part("bar", "tab", 5)).x + at(ui, part("bar", "tab", 5)).w <= at(ui,
        vivid_subkey(vivid_key("bar"), "strip")).w + 0.5f);
    bar_locked = true;
    settle(ui);
    forget();
    vivid_focus_key(ui, part("bar", "tab", 5));
    key(ui, VV_DELETE, 0);
    key(ui, VV_LEFT, VV_ALT);
    CHECK(!sent[VV_DISMISS] && !sent[VV_DROP]);
    CHECK(vivid_tab_removed(2, 0, 3) == 1 && vivid_tab_removed(2, 2, 2) == 1 &&
        vivid_tab_removed(0, 1, 2) == 0);
    CHECK(vivid_tab_removed(3, 3, 0) == 0 && vivid_tab_removed(0, 0, 4) == 0);
}

static struct {
    size_t rows;
    int sort;
    VividSelectMode mode;
    VividRows picked;
    float height, width;
    unsigned revision, compared;
    bool disabled, inner;
} grid;
static const VividColumn columns[] = {{.title = "Name", .sortable = true}, {.title = "Size", .sortable = true,
    .align = VV_ALIGN_END, .min_width = 80}, {.title = "Note", .width = 90}};
static const char *grid_text(Vivid *ui, size_t row, size_t column, void *data) {
    CHECK(data == &grid && row < grid.rows && column < 3);
    return vivid_format(ui, "%zu/%zu", row, column);
}

static size_t weight(size_t row) { return row * 37 % 10; }
static int grid_compare(size_t a, size_t b, size_t column, void *data) {
    (void)data;
    grid.compared++;
    if (column == 0) return (a > b) - (a < b);
    return weight(a) < weight(b) ? -1 : weight(a) > weight(b);
}

static void table_scene(Vivid *ui, VividId parent) {
    TableView(.key = "grid", .columns = columns, .column_count = 3, .rows = grid.rows, .text = grid_text,
        .compare = grid_compare, .data = &grid, .sort = grid.sort, .select = grid.mode,
        .selection = &grid.picked, .height = grid.height, .width = grid.width, .revision = grid.revision,
        .row_height = 30, .disabled = grid.disabled, .action = 5);
}

static VividKey line(size_t row) { return part("grid", "line", row); }

static bool only(size_t row) {
    return vivid_rows_count(&grid.picked) == 1 && vivid_rows_has(&grid.picked, row);
}

static void table(Vivid *ui) {
    memset(&grid, 0, sizeof(grid));
    grid.rows = 100000;
    grid.height = 330;
    grid.mode = VV_SELECT_MANY;
    stage(ui, table_scene);
    CHECK(idle(ui) && at(ui, line(0)).h == 30 && at(ui, line(50)).w < 0);
    NEAR(at(ui, line(0)).y, at(ui, part("grid", "head", 0)).h);
    NEAR(at(ui, part("grid", "head", 0)).w, 145);
    click_at(ui, line(2), 0);
    CHECK(only(2) && sent[VV_CHANGE] == 1 && last.index == 2 && last.data == &grid.picked);
    click_at(ui, line(5), VV_SHIFT);
    CHECK(vivid_rows_count(&grid.picked) == 4 && vivid_rows_has(&grid.picked, 3));
    click_at(ui, line(3), VV_COMMAND);
    CHECK(vivid_rows_count(&grid.picked) == 3 && !vivid_rows_has(&grid.picked, 3));
    click_at(ui, line(7), VV_COMMAND);
    CHECK(vivid_rows_count(&grid.picked) == 4);
    click_at(ui, line(1), 0);
    CHECK(only(1) && vivid_focused(ui, "grid"));
    key(ui, VV_DOWN, 0);
    CHECK(only(2));
    key(ui, VV_DOWN, VV_SHIFT);
    key(ui, VV_DOWN, VV_SHIFT);
    CHECK(vivid_rows_count(&grid.picked) == 3 && vivid_rows_has(&grid.picked, 4));
    key(ui, VV_DOWN, VV_CONTROL);
    key(ui, VV_DOWN, VV_CONTROL);
    CHECK(vivid_rows_count(&grid.picked) == 3);
    key(ui, VV_SPACE, 0);
    CHECK(vivid_rows_count(&grid.picked) == 4 && vivid_rows_has(&grid.picked, 6));
    key(ui, VV_ENTER, 0);
    CHECK(sent[VV_SUBMIT] == 1 && last.index == 6);
    key(ui, VV_END, 0);
    CHECK(only(99999) && at(ui, line(99999)).w > 0);
    NEAR(at(ui, line(99999)).y + 30, 330);
    key(ui, VV_PAGE_UP, 0);
    CHECK(!only(99999) && vivid_rows_count(&grid.picked) == 1);
    key(ui, VV_HOME, 0);
    CHECK(only(0) && at(ui, line(0)).y > 0);
    key(ui, 'a', VV_COMMAND);
    CHECK(vivid_rows_count(&grid.picked) == 100000 && grid.picked.count == 1);
    key(ui, VV_ESCAPE, 0);
    CHECK(!vivid_rows_count(&grid.picked));
    forget();
    key(ui, VV_ESCAPE, 0);
    CHECK(!sent[VV_CHANGE]);
    const VividRect r = at(ui, line(4));
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = r.x + 9, .y = r.y + 9,
        .button = VV_PRIMARY, .clicks = 2});
    CHECK(sent[VV_SUBMIT] == 1 && last.index == 4);
    up(ui, r.x + 9, r.y + 9);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = r.x + 9, .y = r.y + 9,
        .button = VV_SECONDARY});
    CHECK(sent[VV_MENU] == 1 && last.index == 4 && only(4));

    forget();
    click_at(ui, part("grid", "head", 1), 0);
    CHECK(sent[VV_PRESS] == 1 && last.index == 1 && last.value == 2);
    NEAR(at(ui, line(0)).y, at(ui, part("grid", "head", 0)).h);
    CHECK(at(ui, line(10)).y == at(ui, line(0)).y + 30 && at(ui, line(20)).y == at(ui, line(0)).y + 60);
    CHECK(only(4));
    click_at(ui, line(0), 0);
    click_at(ui, line(30), VV_SHIFT);
    CHECK(vivid_rows_count(&grid.picked) == 4 && vivid_rows_has(&grid.picked, 20) &&
        !vivid_rows_has(&grid.picked, 1));
    click_at(ui, part("grid", "head", 1), 0);
    CHECK(last.value == -2 && weight(7) == 9 && at(ui, line(7)).y < at(ui, line(17)).y &&
        at(ui, line(7)).y > 0);
    click_at(ui, part("grid", "head", 1), 0);
    CHECK(last.value == 0 && at(ui, line(1)).y == at(ui, line(0)).y + 30);
    click_at(ui, part("grid", "head", 1), 0);
    click_at(ui, part("grid", "head", 0), 0);
    CHECK(last.index == 0 && last.value == 1);
    grid.sort = -1;
    settle(ui);
    CHECK(at(ui, line(99999)).y > 0);
    click_at(ui, part("grid", "head", 2), 0);
    CHECK(last.index == 0);
    grid.revision = 1;
    settle(ui);
    grid.compared = 0;
    frame(ui);
    CHECK(!grid.compared);
    grid.revision = 0;
    grid.rows = 5;
    settle(ui);
    CHECK(vivid_rows_count(&grid.picked) == 1);
    grid.sort = 0;

    grid.width = 380;
    stage(ui, table_scene);
    const VividRect head = at(ui, part("grid", "head", 0));
    down(ui, head.x + head.w - 3, head.y + 5, 0);
    move(ui, head.x + head.w + 17, head.y + 5);
    NEAR(at(ui, part("grid", "head", 0)).w, head.w + 20);
    CHECK(sent[VV_DRAG] >= 1 && last.index == 0);
    NEAR(last.value, head.w + 20);
    move(ui, 1, head.y + 5);
    NEAR(at(ui, part("grid", "head", 0)).w, 60);
    move(ui, 700, head.y + 5);
    up(ui, 700, head.y + 5);
    CHECK(at(ui, part("grid", "head", 0)).w > 600 && at(ui, part("grid", "head", 1)).w == 80);
    CHECK(at(ui, line(1)).w > 700 && !sent[VV_PRESS]);
    vivid_scroll(ui, 100, 100, 50, 0, 0);
    frame(ui);
    NEAR(at(ui, part("grid", "head", 0)).x, -50);
    NEAR(at(ui, line(1)).x, -50);
    vivid_scroll_set(ui, vivid_subkey(vivid_key("grid"), "sheet"), (VividPoint){0, 0});
    vivid_focus(ui, "grid");
    frame(ui);
    key(ui, VV_RIGHT, 0);
    key(ui, VV_LEFT, VV_SHIFT);
    CHECK(at(ui, part("grid", "head", 0)).w > 600 - 17);
    forget();
    key(ui, VV_ENTER, 0);
    CHECK(sent[VV_PRESS] == 1 && last.value == 1);
    key(ui, VV_ESCAPE, 0);
    settle(ui);
    CHECK(idle(ui));

    grid.mode = VV_SELECT_ONE;
    grid.picked.count = 0;
    grid.width = 0;
    stage(ui, table_scene);
    click_at(ui, line(1), 0);
    click_at(ui, line(3), VV_SHIFT);
    CHECK(only(3));
    click_at(ui, line(3), VV_COMMAND);
    CHECK(!vivid_rows_count(&grid.picked));
    grid.mode = VV_SELECT_NONE;
    frame(ui);
    forget();
    click_at(ui, line(1), 0);
    CHECK(!sent[VV_CHANGE] && !vivid_rows_count(&grid.picked));
    key(ui, VV_ENTER, 0);
    CHECK(sent[VV_SUBMIT] == 1 && last.index == 1);
    grid.disabled = true;
    grid.mode = VV_SELECT_MANY;
    settle(ui);
    forget();
    click_at(ui, line(1), 0);
    click_at(ui, part("grid", "head", 0), 0);
    CHECK(!sent[VV_CHANGE] && !sent[VV_PRESS]);
    grid.disabled = false;
    grid.rows = 0;
    settle(ui);
    CHECK(has_text(ui, "No data") && has_text(ui, "Name"));
    grid.height = 0;
    grid.rows = 4;
    settle(ui);
    CHECK(at(ui, line(3)).h == 30 && idle(ui));
    vivid_rows_free(&grid.picked);
}

static void small_scene(Vivid *ui, VividId parent) {
    static const char *const cells[] = {"a", "b", "c", "d", "e", "f"};
    Table(.key = "small", .columns = columns, .column_count = 3, .cells = cells, .rows = 2,
        .caption = "Letters", .striped = true, .border = true);
    Table(.key = "bare", .columns = columns, .column_count = 3, .rows = 9);
    Table(.key = "void");
}

static void small(Vivid *ui) {
    stage(ui, small_scene);
    CHECK(has_text(ui, "Letters") && has_text(ui, "f") && idle(ui));
    CHECK(at(ui, part("small", "row", 2)).h > 20 && at(ui, part("bare", "row", 1)).h < 0);
}

static struct { size_t count; int64_t picked; unsigned columns; bool odd, down; float height; } data;
static void data_item(Vivid *ui, VividId parent, size_t i, void *context) {
    CHECK(context == &data && i < data.count);
    Text(vivid_format(ui, "Item %zu", i), .font_size = 12);
}

static bool data_keep(size_t i, void *context) { (void)context; return !data.odd || i % 2; }

static int data_compare(size_t a, size_t b, void *context) {
    (void)context;
    return data.down ? (a < b) - (a > b) : 0;
}

static void data_scene(Vivid *ui, VividId parent) {
    DataView(.key = "data", .count = data.count, .item = data_item, .filter = data_keep,
        .compare = data_compare, .data = &data, .columns = data.columns, .height = data.height,
        .selectable = true, .selected = data.picked, .action = 6);
}

static void dataview(Vivid *ui) {
    data.count = 9;
    data.picked = VV_NO_OPTION;
    data.columns = 1;
    data.odd = data.down = false;
    data.height = 0;
    stage(ui, data_scene);
    CHECK(at(ui, part("data", "item", 0)).y < at(ui, part("data", "item", 1)).y && idle(ui));
    data.odd = true;
    frame(ui);
    CHECK(at(ui, part("data", "item", 0)).w < 0 && at(ui, part("data", "item", 7)).w > 0);
    data.down = true;
    frame(ui);
    CHECK(at(ui, part("data", "item", 7)).y < at(ui, part("data", "item", 1)).y);
    click_at(ui, part("data", "item", 5), 0);
    CHECK(data.picked == 5 && sent[VV_CHANGE] == 1);
    key(ui, VV_DOWN, 0);
    CHECK(data.picked == 3);
    key(ui, VV_HOME, 0);
    CHECK(data.picked == 7);
    key(ui, VV_UP, 0);
    CHECK(data.picked == 7);
    key(ui, VV_ENTER, 0);
    CHECK(sent[VV_SUBMIT] == 1 && last.index == 7);
    data.odd = data.down = false;
    data.columns = 4;
    data.picked = 1;
    settle(ui);
    CHECK(at(ui, part("data", "item", 3)).y == at(ui, part("data", "item", 0)).y &&
        at(ui, part("data", "item", 4)).x == at(ui, part("data", "item", 0)).x);
    NEAR(at(ui, part("data", "item", 8)).w, at(ui, part("data", "item", 0)).w);
    key(ui, VV_DOWN, 0);
    CHECK(data.picked == 5);
    key(ui, VV_DOWN, 0);
    CHECK(data.picked == 8);
    key(ui, VV_LEFT, 0);
    CHECK(data.picked == 7);
    data.count = 100000;
    data.height = 200;
    settle(ui);
    CHECK(vivid_stats(ui).nodes < 400 && idle(ui));
    key(ui, VV_END, 0);
    CHECK(data.picked == 99999 && at(ui, part("data", "item", 99999)).y > 0);
    vivid_virtuallist_show(ui, vivid_key("data"), 50000, VV_SHOW_TOP);
    frame(ui);
    NEAR(at(ui, part("data", "item", 50000)).y, 0);
    data.count = 0;
    settle(ui);
    CHECK(has_text(ui, "Nothing to show"));
}

static struct { VividKey picked; VividKeys open; bool own, expanded, loop, wide; unsigned revision,
    asked; float height; } tree;
static bool tree_child(Vivid *ui, VividKey from, size_t index, VividTreeNode *node, void *data_) {
    CHECK(data_ == &tree);
    tree.asked++;
    if (tree.loop) {
        *node = (VividTreeNode){.id = from ? from : 1, .label = "Loop", .branch = true};
        return index == 0;
    }
    if (tree.wide) {
        *node = (VividTreeNode){.id = index + 1, .label = "Leaf"};
        return !from && index < 50000;
    }
    if (index >= 3 || from > 99) return false;
    const VividKey id = from * 10 + index + 1;
    *node = (VividTreeNode){.id = id, .label = vivid_format(ui, "%s %llu", id == 13 ? "Special" : "Node",
        (unsigned long long)id), .branch = id < 100, .disabled = id == 2};
    return true;
}

static void tree_scene(Vivid *ui, VividId parent) {
    TreeView(.key = "tree", .child = tree_child, .data = &tree, .selected = tree.picked,
        .open = tree.own ? NULL : &tree.open, .expanded = tree.expanded, .revision = tree.revision,
        .height = tree.height, .lines = true, .action = 7);
}

static VividRect node(Vivid *ui, VividKey id) { return at(ui, part("tree", "line", id)); }
static void trees(Vivid *ui) {
    memset(&tree, 0, sizeof(tree));
    stage(ui, tree_scene);
    CHECK(node(ui, 3).w > 0 && node(ui, 11).w < 0 && idle(ui));
    click_at(ui, part("tree", "line", 1), 0);
    CHECK(tree.picked == 1 && sent[VV_CHANGE] == 1 && sent[VV_PRESS] == 1 && last.value == 1 &&
        !strcmp("Node 1", "Node 1"));
    CHECK(node(ui, 11).y > node(ui, 1).y && node(ui, 11).y < node(ui, 2).y && vivid_keys_has(&tree.open, 1));
    tree.picked = 3;
    frame(ui);
    click(ui, node(ui, 11).x + 6 + 16 + 5, node(ui, 11).y + 10);
    CHECK(tree.picked == 3 && node(ui, 111).w > 0);
    vivid_focus(ui, "tree");
    key(ui, VV_HOME, 0);
    CHECK(tree.picked == 1);
    key(ui, VV_RIGHT, 0);
    CHECK(tree.picked == 11);
    key(ui, VV_RIGHT, 0);
    CHECK(tree.picked == 111);
    key(ui, VV_RIGHT, 0);
    CHECK(tree.picked == 111);
    key(ui, VV_LEFT, 0);
    CHECK(tree.picked == 11);
    key(ui, VV_LEFT, 0);
    CHECK(tree.picked == 11 && node(ui, 111).w < 0);
    key(ui, VV_LEFT, 0);
    CHECK(tree.picked == 1);
    key(ui, VV_UP, 0);
    CHECK(tree.picked == 1);
    vivid_text(ui, "s");
    frame(ui);
    CHECK(tree.picked == 13);
    key(ui, VV_DOWN, 0);
    CHECK(tree.picked == 3);
    key(ui, VV_DOWN, 0);
    CHECK(tree.picked == 3);
    key(ui, VV_SPACE, 0);
    CHECK(node(ui, 31).w > 0);
    key(ui, VV_END, 0);
    CHECK(tree.picked == 33);
    key(ui, VV_ENTER, 0);
    CHECK(sent[VV_SUBMIT] == 1 && last.index == 33);
    const VividRect r = node(ui, 32);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = r.x + 60, .y = r.y + 9,
        .button = VV_SECONDARY});
    CHECK(tree.picked == 32 && sent[VV_MENU] == 1 && last.index == 32);
    vivid_keys_free(&tree.open);
    tree.own = tree.expanded = true;
    tree.height = 120;
    tree.revision = 1;
    stage(ui, tree_scene);
    CHECK(node(ui, 111).w > 0 && node(ui, 333).w < 0);
    tree.asked = 0;
    frame(ui);
    CHECK(tree.asked < 15);
    CHECK(vivid_treeview_show(ui, vivid_key("tree"), 333, VV_SHOW_BOTTOM) &&
        !vivid_treeview_show(ui, vivid_key("tree"), 21, VV_SHOW_TOP));
    frame(ui);
    NEAR(node(ui, 333).y + node(ui, 333).h, 120);
    tree.loop = true;
    tree.revision++;
    settle(ui);
    CHECK(idle(ui) && !vivid_stats(ui).overflow);
    tree.loop = false;
    tree.wide = true;
    tree.revision++;
    tree.picked = 1;
    settle(ui);
    vivid_focus(ui, "tree");
    key(ui, VV_END, 0);
    CHECK(tree.picked == 50000 && node(ui, 50000).w > 0 && vivid_stats(ui).nodes < 200);
}

static int payload = 42;
static bool far_kind;
static void drag_scene(Vivid *ui, VividId parent) {
    Draggable("card", .key = "card", .label = "Card", .payload = &payload) Text("Card", .height = 40);
    Draggable("stone", .key = "stone", .label = "Stone", .payload = &payload,
        .disabled = true) Text("Stone", .height = 40);
    DropTarget(far_kind ? "tree" : "coin card", .key = "slot", .label = "Slot", .height = 60, .action = 8)
        Column(.key = "fill", .height = VV_FLEX(1), .fill = VV_COLOR(0x102030)) Text("Slot");
}

static unsigned color_at(const Vivid *ui, float x, float y) {
    enum { W = 400, H = 500 };
    static uint8_t pixels[W * H * 4];
    vv_raster(ui, pixels, W, H);
    const uint8_t *p = pixels + ((size_t)y * W + (size_t)x) * 4;
    return (unsigned)p[0] << 16 | (unsigned)p[1] << 8 | p[2];
}

static void drags(Vivid *ui) {
    far_kind = false;
    stage(ui, drag_scene);
    const VividRect card = rect_of(ui, "card"), slot = rect_of(ui, "slot"), stone = rect_of(ui, "stone");
    down(ui, card.x + 10, card.y + 10, 0);
    move(ui, card.x + 30, card.y + 10);
    CHECK(has_text(ui, "Card") && vivid_dragging(ui, NULL, NULL, NULL));
    CHECK(rect_of(ui, "fill").w == slot.w && rect_of(ui, "fill").h == 60);
    const unsigned plain = color_at(ui, slot.x + 200, slot.y + 30);
    CHECK(plain == 0x102030);
    move(ui, slot.x + 10, slot.y + 10);
    CHECK(color_at(ui, slot.x + 200, slot.y + 30) != plain);
    up(ui, slot.x + 10, slot.y + 10);
    CHECK(color_at(ui, slot.x + 200, slot.y + 30) == plain);
    CHECK(sent[VV_DROP] == 1 && last.data == &payload && !vivid_dragging(ui, NULL, NULL, NULL));
    settle(ui);
    CHECK(idle(ui));
    down(ui, stone.x + 10, stone.y + 10, 0);
    move(ui, slot.x + 10, slot.y + 10);
    up(ui, slot.x + 10, slot.y + 10);
    CHECK(sent[VV_DROP] == 1);
    down(ui, card.x + 10, card.y + 10, 0);
    move(ui, slot.x + 10, slot.y + 10);
    key(ui, VV_ESCAPE, 0);
    up(ui, slot.x + 10, slot.y + 10);
    CHECK(sent[VV_DROP] == 1);
    vivid_focus(ui, "card");
    CHECK(!vivid_focus(ui, "slot"));
    key(ui, VV_ENTER, 0);
    CHECK(vivid_focus(ui, "slot"));
    frame(ui);
    key(ui, VV_ENTER, 0);
    CHECK(sent[VV_DROP] == 2 && last.data == &payload && vivid_focused(ui, "card"));
    key(ui, VV_SPACE, 0);
    key(ui, VV_ESCAPE, 0);
    CHECK(!vivid_focus(ui, "slot"));
    far_kind = true;
    frame(ui);
    vivid_focus(ui, "card");
    key(ui, VV_ENTER, 0);
    CHECK(!vivid_focus(ui, "slot"));
    settle(ui);
    CHECK(idle(ui));
}

static char order[40];
static size_t order_count;
static bool sideways, handles, order_locked;
static float order_height, order_gap = 10;
static void order_row(Vivid *ui, VividId parent, size_t i, void *data_) {
    (void)data_;
    Column(.id = vivid_indexkey(77, (uint64_t)order[i]), .width = 60, .height = 30) {}
}

static void order_scene(Vivid *ui, VividId parent) {
    SortableList(.key = "order", .count = order_count, .row = order_row, .gap = order_gap,
        .horizontal = sideways, .grip = handles, .height = order_height,
        .disabled = order_locked, .action = 9);
}

static VividRect letter(Vivid *ui, char c) { return at(ui, vivid_indexkey(77, (uint64_t)c)); }
static void order_reset(void) { for (size_t i = 0; i < sizeof(order); ++i) order[i] = (char)('A' + i); }
static bool is(const char *expect) { return !strncmp(order, expect, strlen(expect)); }
static void orders(Vivid *ui) {
    order_reset();
    order_count = 4;
    sideways = handles = order_locked = false;
    order_height = 0;
    static const float gaps[][2] = {{0, 4}, {-1, 0}, {10, 10}};
    for (unsigned i = 0; i < 3; ++i) {
        order_gap = gaps[i][0];
        stage(ui, order_scene);
        NEAR(letter(ui, 'B').y - letter(ui, 'A').y, 30 + gaps[i][1]);
    }
    down(ui, 20, letter(ui, 'A').y + 5, 0);
    move(ui, 20, letter(ui, 'B').y + 5);
    move(ui, 20, letter(ui, 'C').y + 20);
    up(ui, 20, letter(ui, 'C').y + 20);
    CHECK(sent[VV_DROP] == 1 && last.index == 0 && last.value == 2 && is("BCAD"));
    down(ui, 20, letter(ui, 'D').y + 5, 0);
    move(ui, 20, letter(ui, 'C').y + 5);
    up(ui, 20, letter(ui, 'B').y + 2);
    CHECK(is("DBCA"));
    down(ui, 20, letter(ui, 'B').y + 5, 0);
    move(ui, 20, letter(ui, 'B').y + 25);
    up(ui, 20, letter(ui, 'C').y + 2);
    CHECK(is("DBCA") && sent[VV_DROP] == 2);
    vivid_focus_key(ui, part("order", "rows", 0));
    key(ui, VV_DOWN, 0);
    CHECK(vivid_key_focused(ui, part("order", "rows", 1)) && is("DBCA"));
    key(ui, VV_DOWN, VV_ALT);
    CHECK(is("DCBA") && vivid_key_focused(ui, part("order", "rows", 2)));
    key(ui, VV_SPACE, 0);
    key(ui, VV_UP, 0);
    key(ui, VV_UP, 0);
    CHECK(is("BDCA") && vivid_key_focused(ui, part("order", "rows", 0)));
    key(ui, VV_ESCAPE, 0);
    CHECK(is("DCBA") && vivid_key_focused(ui, part("order", "rows", 2)));
    key(ui, VV_SPACE, 0);
    key(ui, VV_END, 0);
    key(ui, VV_ENTER, 0);
    key(ui, VV_UP, 0);
    CHECK(is("DCAB") && vivid_key_focused(ui, part("order", "rows", 2)));
    settle(ui);
    CHECK(idle(ui));

    order_reset();
    handles = true;
    order_count = 40;
    order_height = 200;
    stage(ui, order_scene);
    down(ui, 60, letter(ui, 'A').y + 10, 0);
    move(ui, 60, letter(ui, 'C').y + 10);
    up(ui, 60, letter(ui, 'C').y + 10);
    CHECK(is("ABCD"));
    down(ui, 8, letter(ui, 'A').y + 10, 0);
    move(ui, 8, 100);
    move(ui, 8, 195);
    CHECK(vivid_changed(ui));
    for (int i = 0; i < 400; ++i) frame(ui);
    CHECK(!vivid_changed(ui));
    NEAR(vivid_scroll_offset(ui, vivid_key("order")).y, vivid_scroll_limit(ui, vivid_key("order")).y);
    up(ui, 8, 199);
    CHECK(order[39] == 'A' && order[0] == 'B');

    order_reset();
    sideways = true;
    handles = false;
    order_count = 4;
    order_height = 0;
    stage(ui, order_scene);
    down(ui, letter(ui, 'A').x + 5, 10, 0);
    move(ui, letter(ui, 'B').x + 50, 10);
    up(ui, letter(ui, 'B').x + 50, 10);
    CHECK(is("BACD"));
    vivid_focus_key(ui, part("order", "rows", 0));
    key(ui, VV_RIGHT, VV_ALT);
    CHECK(is("ABCD"));
    order_locked = true;
    settle(ui);
    down(ui, letter(ui, 'A').x + 5, 10, 0);
    move(ui, letter(ui, 'B').x + 50, 10);
    up(ui, letter(ui, 'B').x + 50, 10);
    CHECK(is("ABCD") && !vivid_focus_key(ui, part("order", "rows", 0)));
    order_count = 0;
    settle(ui);
    CHECK(idle(ui));
}

static bool update(void *state, VividEvent e) {
    (void)state;
    if (!e.action) return false;
    last = e;
    last.text = NULL;
    sent[e.kind]++;
    if ((e.action == 3 || e.action == 4) && e.kind == VV_CHANGE && mirror) tab = e.index;
    if (e.action == 6 && e.kind == VV_CHANGE) data.picked = e.index;
    if (e.action == 7 && e.kind == VV_CHANGE) { tree.picked = (VividKey)e.index; CHECK(e.text && *e.text); }
    if (e.action == 9) vivid_reorder(order, order_count, 1, (size_t)e.index, (size_t)e.value);
    return true;
}

int main(void) {
    const VividApp app = {.view = view, .update = update};
    Vivid *ui = vivid_create(&app, NULL);
    frame(ui);
    uniform(ui);
    speed(ui);
    varied(ui);
    tail(ui);
    focus_kept(ui);
    sets();
    accordion(ui);
    shows(ui);
    tabs(ui);
    bar(ui);
    table(ui);
    small(ui);
    dataview(ui);
    trees(ui);
    drags(ui);
    orders(ui);
    CHECK(!vivid_stats(ui).overflow);
    vivid_destroy(ui);
    return REPORT("Data");
}
