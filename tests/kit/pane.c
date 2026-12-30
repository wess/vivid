#include "../check.h"

#include <vivid/kit.h>
#include "../../src/kit/pane/pane.h"

static void (*scene)(Vivid *ui, VividId parent);
static VividEvent last;
static unsigned sent[VV_EVENT_KINDS];
static double now;

static void view(Vivid *ui, const void *state) {
    (void)state;
    Column(.width = VV_FILL, .height = VV_FILL, .align = VV_STRETCH) if (scene) scene(ui, parent);
}

static void frame(Vivid *ui) { vivid_frame(ui, 600, 400, 1, now += 0.016); }
static void settle(Vivid *ui) { for (int i = 0; i < 4; ++i) frame(ui); }
static void forget(void) { memset(sent, 0, sizeof(sent)); last = (VividEvent){0}; }
static void stage(Vivid *ui, void (*next)(Vivid *, VividId)) {
    scene = NULL;
    vivid_blur(ui);
    frame(ui);
    scene = next;
    settle(ui);
    forget();
}

static void pointer(Vivid *ui, VividEventKind kind, float x, float y, VividButton button, int clicks) {
    vivid_mouse(ui, (VividPointer){.kind = kind, .x = x, .y = y, .button = button, .clicks = clicks});
    frame(ui);
}

static void down(Vivid *ui, float x, float y) { pointer(ui, VV_POINTER_DOWN, x, y, VV_PRIMARY, 1); }
static void up(Vivid *ui, float x, float y) { vivid_pointer(ui, x, y, 0); frame(ui); }
static void move(Vivid *ui, float x, float y) { vivid_pointer(ui, x, y, -1); frame(ui); }

static void key(Vivid *ui, VividKeyboardKey k, unsigned modifiers) {
    vivid_keyboard(ui, k, modifiers);
    frame(ui);
}

static bool idle(const Vivid *ui) { return !vivid_changed(ui) && !isfinite(vivid_deadline(ui)); }
static VividRect at(const Vivid *ui, VividKey id) {
    VividRect r = {-1, -1, -1, -1};
    vivid_rect(ui, id, &r);
    return r;
}

static void click_at(Vivid *ui, VividKey id) {
    const VividRect r = at(ui, id);
    CHECK(r.w > 0);
    down(ui, r.x + r.w / 2, r.y + r.h / 2);
    up(ui, r.x + r.w / 2, r.y + r.h / 2);
}

static bool note(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui; (void)context;
    static char text[64];
    snprintf(text, sizeof(text), "%s", e->text ? e->text : "");
    sent[e->kind]++;
    last = *e;
    last.text = text;
    return true;
}

static const char *text_of(const VividPanes *p) {
    static char out[4096];
    const size_t size = vivid_panes_save(p, out, sizeof(out));
    CHECK(size == strlen(out));
    return out;
}
#define SAME(p, text) CHECK(!strcmp(text_of(p), text))
static VividPanes *loaded(const char *text) {
    VividPanes *p = vivid_panes(NULL, 0);
    char error[96];
    CHECK(vivid_panes_load(p, text, strlen(text), error, sizeof(error)) && !*error);
    return p;
}

static void sound(const VividPanes *p) {
    size_t used = 0, panes = 0;
    for (size_t i = 0; i < p->count; ++i) {
        const VvCell *c = &p->cells[i];
        const uint32_t id = (uint32_t)i + 1;
        if (!c->name) { CHECK(!c->items && !c->count); continue; }
        used++;
        CHECK(c->up ? vv_cell_of(p, c->up)->first == id ||
            vv_cell_of(p, c->up)->second == id : p->root == id);
        CHECK(vv_cell_depth(p, id) <= VV_SPLIT_DEPTH);
        if (c->split) {
            CHECK(vv_cell_of(p, c->first)->up == id && vv_cell_of(p, c->second)->up == id && !c->count);
            CHECK(c->ratio >= 0.1f && c->ratio <= 0.9f);
            continue;
        }
        panes++;
        CHECK(c->count ? c->active < c->count : !c->up && !c->active);
    }
    CHECK(used + p->unused == p->count && used == panes * 2 - 1 && vivid_panes_count(p) == panes);
    CHECK(vv_pane_cell(p, 0) && !vv_items_repeat(p));
}

static void model(void) {
    CHECK(!vivid_panes((uint64_t[]){1, 2, 1}, 3));
    VividPanes *p = vivid_panes((uint64_t[]){1, 2, 3}, 3);
    const VividPane first = vivid_panes_focused(p);
    uint64_t item = 0;
    const uint64_t *items;
    CHECK(first && vivid_panes_count(p) == 1 && vivid_panes_active(p, 0, &item) && item == 1);
    CHECK(vivid_panes_items(p, 0, &items) == 3 && items[2] == 3);
    SAME(p, "p0@1,2,3");
    CHECK(!vivid_panes_activate(p, 1) && vivid_panes_activate(p, 3) && !vivid_panes_activate(p, 9));
    const VividPane right = vivid_panes_split(p, 0, VV_PANE_RIGHT, 4);
    CHECK(right && right != first && vivid_panes_focused(p) == right);
    SAME(p, "h0.5(p2@1,2,3|p0@4)");
    CHECK(vivid_panes_split(p, first, VV_PANE_UP, 2));
    SAME(p, "h0.5(v0.5(p0@2|p1@1,3)|p0@4)");
    sound(p);
    CHECK(!vivid_panes_split(p, right, VV_PANE_DOWN, 4));
    CHECK(!vivid_panes_split(p, right, VV_PANE_CENTER, 7) && !vivid_panes_split(p, 999, VV_PANE_LEFT, 7) &&
        !vivid_panes_split(p, right, (VividPaneSide)77, 7));
    CHECK(vivid_panes_move(p, 4, first, VV_PANE_CENTER, 1));
    SAME(p, "v0.5(p0@2|p1@1,4,3)");
    CHECK(vivid_panes_focused(p) == first && !vivid_panes_find(p, 99) && vivid_panes_find(p, 4) == first);
    CHECK(vivid_panes_move(p, 1, first, VV_PANE_CENTER, SIZE_MAX) &&
        !vivid_panes_move(p, 1, first, VV_PANE_CENTER, 50));
    SAME(p, "v0.5(p0@2|p0@4,3,1)");
    CHECK(vivid_panes_move(p, 1, first, VV_PANE_CENTER, 0) && vivid_panes_activate(p, 3));
    SAME(p, "v0.5(p0@2|p2@1,4,3)");
    CHECK(vivid_panes_close(p, 3) && !vivid_panes_close(p, 3));
    SAME(p, "v0.5(p0@2|p1@1,4)");
    CHECK(vivid_panes_close(p, 1));
    SAME(p, "v0.5(p0@2|p0@4)");
    CHECK(vivid_panes_open(p, 5, 0) && vivid_panes_open(p, 2, 0) && !vivid_panes_open(p, 2, 0));
    SAME(p, "v0.5(p0@2|p1@4,5)");
    CHECK(vivid_panes_focused(p) != first && vivid_panes_close(p, 2) && vivid_panes_focused(p) == first);
    CHECK(vivid_panes_close(p, 4) && vivid_panes_close(p, 5) && vivid_panes_count(p) == 1 &&
        !vivid_panes_active(p, 0, &item));
    SAME(p, "p0@");
    CHECK(vivid_panes_split(p, 0, VV_PANE_LEFT, 8) == first);
    SAME(p, "p0@8");
    sound(p);
    vivid_panes_free(p);
    vivid_panes_free(NULL);
    CHECK(!vivid_panes_count(NULL) && !vivid_panes_open(NULL, 1, 0) &&
        !vivid_panes_split(NULL, 0, VV_PANE_LEFT, 1) && !vivid_panes_close(NULL, 1) &&
        !vivid_panes_at(NULL, 0) && !vivid_panes_focus_next(NULL, 1) &&
        !vivid_panes_resize(NULL, VV_PANE_LEFT, 0.1f) && !vivid_panes_save(NULL, NULL, 0));
}

static uint64_t shown(const VividPanes *p) {
    uint64_t item = 0;
    vivid_panes_active(p, 0, &item);
    return item;
}

static void walking(void) {
    VividPanes *p = loaded("v0.6(h0.3(p0@1|v0.2(p0@2|p1@30,3))|p0@4)");
    CHECK(shown(p) == 1);
    CHECK(vivid_panes_focus_side(p, VV_PANE_RIGHT) && shown(p) == 3);
    CHECK(!vivid_panes_focus_side(p, VV_PANE_RIGHT) &&
        vivid_panes_focus_side(p, VV_PANE_UP) && shown(p) == 2);
    CHECK(!vivid_panes_focus_side(p, VV_PANE_UP) && vivid_panes_focus_side(p, VV_PANE_LEFT) && shown(p) == 1);
    CHECK(vivid_panes_focus_side(p, VV_PANE_DOWN) && shown(p) == 4 &&
        !vivid_panes_focus_side(p, VV_PANE_LEFT));
    CHECK(vivid_panes_focus_side(p, VV_PANE_UP) && shown(p) == 3 &&
        !vivid_panes_focus_side(p, VV_PANE_CENTER));
    CHECK(vivid_panes_focus_next(p, 1) && shown(p) == 4 && vivid_panes_focus_next(p, 1) && shown(p) == 1);
    CHECK(vivid_panes_focus_next(p, -1) && shown(p) == 4 && vivid_panes_focus_next(p, -2) && shown(p) == 2);
    CHECK(!vivid_panes_focus_next(p, 4) && vivid_panes_focus_next(p, INT32_MIN + 1) && shown(p) == 3);
    CHECK(vivid_panes_tab_next(p, 1) && shown(p) == 30 && vivid_panes_tab_next(p, -1) && shown(p) == 3 &&
        !vivid_panes_tab_next(p, INT32_MIN));
    CHECK(vivid_panes_resize(p, VV_PANE_DOWN, 0.1f));
    SAME(p, "v0.6(h0.3(p0@1|v0.3(p0@2|p1@30,3))|p0@4)");
    CHECK(vivid_panes_resize(p, VV_PANE_LEFT, 5) && !vivid_panes_resize(p, VV_PANE_LEFT, 5) &&
        !vivid_panes_resize(p, VV_PANE_LEFT, NAN));
    SAME(p, "v0.6(h0.1(p0@1|v0.3(p0@2|p1@30,3))|p0@4)");
    vivid_panes_equalize(p);
    SAME(p, "v0.5(h0.5(p0@1|v0.5(p0@2|p1@30,3))|p0@4)");
    vivid_panes_zoom(p, true);
    CHECK(vivid_panes_zoomed(p) && vivid_panes_split(p, 0, VV_PANE_RIGHT, 5) && !vivid_panes_zoomed(p));
    sound(p);
    vivid_panes_free(p);
}

static void saving(void) {
    const char *const good[] = {"h0.35(p1@1,2|v0.5(p0@3|p2@4,5,6))", "p0@42", "p0@",
        "p0@18446744073709551615", "v0.1235(p0@0|p0@9)"};
    for (size_t i = 0; i < sizeof(good) / sizeof(*good); ++i) {
        VividPanes *p = loaded(good[i]);
        SAME(p, good[i]);
        sound(p);
        vivid_panes_free(p);
    }
    VividPanes *p = loaded(" \n p0@42\t ");
    SAME(p, "p0@42");
    static const struct { const char *text, *why; } bad[] = {
        {"", "Expected 'p', 'h' or 'v' at byte 0"}, {"x", "Expected 'p', 'h' or 'v' at byte 0"},
        {"  p@1", "Expected the number of the active tab at byte 3"}, {"p0-1", "Expected '@' at byte 2"},
        {"p1@5", "The active tab is out of range at byte 4"}, {"p0@1,", "Expected an item at byte 5"},
        {"h1.5(p0@1|p0@2)", "Expected a share between 0 and 1 at byte 1"}, {"h0(p0@1|p0@2)",
        "Expected a share between 0 and 1 at byte 1"}, {"hnan(p0@1|p0@2)",
        "Expected a share between 0 and 1 at byte 1"}, {"h0.5p", "Expected '(' at byte 4"}, {"h0.5(p0@1p0@2)",
        "Expected '|' at byte 9"}, {"h0.5(p0@1|p0@2", "Expected ')' at byte 14"}, {"p0@1extra",
        "Unexpected text after the layout at byte 4"}, {"p1@", "Expected an item at byte 3"},
        {"h0.5(p0@|p0@1)", "Expected an item at byte 8"}, {"p0@18446744073709551616",
        "Expected an item at byte 3"}, {"h0.5(p0@1|p0@1)", "An item is there twice at byte 15"}, {"p0@1,2,1",
        "An item is there twice at byte 8"},
    };
    char error[96];
    for (size_t i = 0; i < sizeof(bad) / sizeof(*bad); ++i) {
        CHECK(!vivid_panes_load(p, bad[i].text, strlen(bad[i].text), error, sizeof(error)));
        if (strcmp(error, bad[i].why)) fprintf(stderr, "%s: %s\n", bad[i].text, error);
        CHECK(!strcmp(error, bad[i].why));
    }
    SAME(p, "p0@42");
    CHECK(!vivid_panes_load(p, "x", 1, NULL, 0) && !vivid_panes_load(p, NULL, 5, error, 4) &&
        strlen(error) == 3);

    char small[6];
    CHECK(vivid_panes_load(p, good[0], strlen(good[0]), NULL, 0) &&
        vivid_panes_save(p, small, sizeof(small)) == strlen(good[0]) && !strcmp(small, "h0.35"));
    CHECK(vivid_panes_save(p, NULL, 0) == strlen(good[0]) &&
        vivid_panes_save(p, small, 1) == strlen(good[0]) && !*small);
    const VividPane old = vivid_panes_focused(p);
    CHECK(vivid_panes_load(p, "p0@7", 4, NULL, 0) && vivid_panes_focused(p) != old &&
        !vivid_panes_focus(p, old));

    enum { DEEP = 200000 };
    char *deep = malloc(DEEP * 5 + 1);
    for (int i = 0; i < DEEP; ++i) memcpy(deep + i * 5, "h0.5(", 5);
    CHECK(!vivid_panes_load(p, deep, DEEP * 5, error, sizeof(error)) &&
        !strncmp(error, "Splits are too deep", 19));
    free(deep);
    int splits = 0;
    while (splits < 100 && vivid_panes_split(p, 0, splits % 2 ? VV_PANE_DOWN : VV_PANE_RIGHT,
            100 + (uint64_t)splits))
        splits++;
    CHECK(splits == VV_SPLIT_DEPTH);
    sound(p);
    static char all[4096], again[4096];
    CHECK(vivid_panes_load(p, all, vivid_panes_save(p, all, sizeof(all)), NULL, 0) &&
        vivid_panes_save(p, again, sizeof(again)) && !strcmp(all, again));
    vivid_panes_free(p);
}

static unsigned seed = 11;
static unsigned any(unsigned below) { seed = seed * 1103515245u + 12345u; return (seed >> 16) % below; }

static void chance(void) {
    VividPanes *p = vivid_panes((uint64_t[]){0}, 1), *twin = vivid_panes(NULL, 0);
    char text[4096], error[96];
    for (int i = 0; i < 6000; ++i) {
        const VividPane pane = vivid_panes_at(p, any(12));
        const uint64_t item = any(40);
        switch (any(8)) {
            case 0: vivid_panes_open(p, item, pane); break;
            case 1: case 2: vivid_panes_split(p, pane, (VividPaneSide)any(6), item); break;
            case 3: case 4: vivid_panes_move(p, item, pane, (VividPaneSide)any(5), any(6)); break;
            case 5: vivid_panes_close(p, item); break;
            case 6: vivid_panes_focus_side(p, (VividPaneSide)any(5)); break;
            default: vivid_panes_resize(p, (VividPaneSide)any(5), (float)any(100) / 100); break;
        }
        if (i % 7) continue;
        sound(p);
        CHECK(vivid_panes_dividers(p, NULL, 0) + 1 == vivid_panes_count(p));
        const size_t size = vivid_panes_save(p, text, sizeof(text));
        CHECK(vivid_panes_load(twin, text, size, error, sizeof(error)));
        SAME(twin, text);
        for (int bit = 0; bit < 3 && size; ++bit) text[any((unsigned)size)] = "phv@,|().0123456789x"[any(20)];
        vivid_panes_load(twin, text, any((unsigned)size + 1), error, sizeof(error));
        sound(twin);
    }
    vivid_panes_free(p);
    vivid_panes_free(twin);
}

static VividSplitPanel split;
static void dividers(void) {
    static const char text[] = "h0.25(p0@1|v0.5(h0.75(p0@2|p0@3)|p0@4))";
    const uint64_t one = 1;
    char out[128];
    VividPanes *p = vivid_panes(&one, 1);
    VividPaneDivider d[4] = {{0}};
    CHECK(!vivid_panes_dividers(p, d, 4) && !vivid_panes_divider(p, 0, VV_PANE_LEFT) &&
        !vivid_panes_dividers(NULL, d, 4));
    CHECK(vivid_panes_load(p, text, strlen(text), NULL, 0));
    CHECK(vivid_panes_dividers(p, NULL, 0) == 3 && vivid_panes_dividers(p, d, 2) == 3 && !d[2].id);
    CHECK(vivid_panes_dividers(p, d, 4) == 3 && !d[0].vertical && d[1].vertical && !d[2].vertical);
    CHECK(d[0].ratio == 0.25f && d[1].ratio == 0.5f && d[2].ratio == 0.75f &&
        vivid_panes_ratio(p, d[2].id) == 0.75f);
    const VividPane inner = vivid_panes_find(p, 2), first = vivid_panes_find(p, 1);
    CHECK(vivid_panes_divider(p, inner, VV_PANE_LEFT) == d[2].id &&
        vivid_panes_divider(p, inner, VV_PANE_DOWN) == d[1].id);
    CHECK(vivid_panes_divider(p, first, VV_PANE_RIGHT) == d[0].id &&
        !vivid_panes_divider(p, first, VV_PANE_UP));
    CHECK(!vivid_panes_divider(p, inner, VV_PANE_CENTER) && !vivid_panes_divider(p, 999, VV_PANE_LEFT));
    CHECK(vivid_panes_ratio_set(p, d[1].id, 0.3f) && !vivid_panes_ratio_set(p, d[1].id, 0.3f));
    CHECK(vivid_panes_ratio_set(p, d[2].id, 7) && vivid_panes_ratio(p, d[2].id) == 0.9f);
    CHECK(!vivid_panes_ratio_set(p, inner, 0.5f) && !vivid_panes_ratio_set(p, 0, 0.5f) &&
        !vivid_panes_ratio_set(p, d[0].id, NAN));
    CHECK(vivid_panes_ratio(p, inner) == 0 && vivid_panes_ratio(p, 999) == 0);
    vivid_panes_save(p, out, sizeof(out));
    CHECK(!strcmp(out, "h0.25(p0@1|v0.3(h0.9(p0@2|p0@3)|p0@4))"));
    vivid_panes_free(p);
}

static void split_scene(Vivid *ui, VividId parent) {
    VividSplitPanel p = split;
    p.key = "split";
    p.on = note;
    VV_INSIDE(vivid_splitpanel(ui, parent, p)) {
        SplitPane() Column(.key = "one", .width = VV_FILL, .height = VV_FILL) {}
        SplitPane() Column(.key = "two", .width = VV_FILL, .height = VV_FILL) {}
        SplitPane() Column(.key = "three", .width = VV_FILL, .height = VV_FILL) {}
    }
}

static VividKey handle(void) { return vivid_subkey(vivid_key("split"), "handle"); }

static void splitting(Vivid *ui) {
    split = (VividSplitPanel){0};
    stage(ui, split_scene);
    CHECK(idle(ui));
    NEAR(rect_of(ui, "one").w, 297);
    NEAR(rect_of(ui, "two").x, 303);
    NEAR(rect_of(ui, "one").h, 400);
    CHECK(rect_of(ui, "three").w < 0);
    CHECK(at(ui, handle()).w == 6);
    down(ui, 302, 200);
    move(ui, 304, 200);
    NEAR(rect_of(ui, "one").w, 299);
    move(ui, 203, 200);
    NEAR(rect_of(ui, "one").w, 198);
    CHECK(sent[VV_CHANGE] == 2);
    NEAR(last.value * 594, 198);
    move(ui, -500, 200);
    NEAR(rect_of(ui, "one").w, 40);
    move(ui, 5000, 200);
    NEAR(rect_of(ui, "two").w, 40);
    up(ui, 5000, 200);
    CHECK(vivid_key_focused(ui, handle()));
    key(ui, VV_LEFT, 0);
    NEAR(rect_of(ui, "two").w, 56);
    key(ui, VV_LEFT, VV_SHIFT);
    NEAR(rect_of(ui, "two").w, 120);
    key(ui, VV_HOME, 0);
    NEAR(rect_of(ui, "one").w, 40);
    key(ui, VV_LEFT, 0);
    NEAR(rect_of(ui, "one").w, 40);
    key(ui, VV_END, 0);
    NEAR(rect_of(ui, "two").w, 40);
    key(ui, VV_ENTER, 0);
    NEAR(rect_of(ui, "one").w, 297);
    key(ui, VV_RIGHT, 0);
    const VividRect r = at(ui, handle());
    pointer(ui, VV_POINTER_DOWN, r.x + 3, 100, VV_PRIMARY, 2);
    move(ui, r.x + 9, 100);
    up(ui, r.x + 9, 100);
    NEAR(rect_of(ui, "one").w, 297);
    CHECK(last.value == 0.5f && idle(ui));

    split.ratio = 0.25f;
    settle(ui);
    NEAR(rect_of(ui, "one").w, 148.5);
    split = (VividSplitPanel){.vertical = true, .min_first = 100, .min_second = 390, .handle = 10};
    stage(ui, split_scene);
    NEAR(rect_of(ui, "one").h, 100);
    NEAR(rect_of(ui, "two").y, 110);
    split = (VividSplitPanel){.disabled = true};
    stage(ui, split_scene);
    down(ui, 300, 200);
    move(ui, 200, 200);
    up(ui, 200, 200);
    NEAR(rect_of(ui, "one").w, 297);
    CHECK(!sent[VV_CHANGE] && !vivid_focus(ui, "split"));
    split = (VividSplitPanel){.min_first = -1, .min_second = -1};
    stage(ui, split_scene);
    down(ui, 300, 200);
    move(ui, -500, 200);
    CHECK(rect_of(ui, "one").w < 1 && last.value == 0);
    move(ui, 5000, 200);
    CHECK(rect_of(ui, "two").w < 1 && last.value == 1);
    up(ui, 5000, 200);
    key(ui, VV_HOME, 0);
    CHECK(rect_of(ui, "one").w < 1 && last.value == 0);
    split = (VividSplitPanel){.min_first = 1e9f, .min_second = 1e9f, .width = 3};
    stage(ui, split_scene);
    CHECK(idle(ui));
}

static void closing(Vivid *ui) {
    split = (VividSplitPanel){.collapse = VV_SPLIT_BOTH, .min_first = 100, .min_second = 100, .ratio = 0.4f};
    stage(ui, split_scene);
    down(ui, 240, 200);
    move(ui, 80, 200);
    NEAR(rect_of(ui, "one").w, 100);
    move(ui, 40, 200);
    CHECK(rect_of(ui, "one").w < 0 && last.value == 0);
    NEAR(rect_of(ui, "two").w, 594);
    move(ui, 150, 200);
    CHECK(rect_of(ui, "one").w > 100);
    move(ui, 580, 200);
    CHECK(rect_of(ui, "two").w < 0 && last.value == 1);
    up(ui, 580, 200);
    key(ui, VV_RIGHT, 0);
    CHECK(rect_of(ui, "two").w < 0);
    key(ui, VV_LEFT, 0);
    CHECK(rect_of(ui, "two").w > 0);
    key(ui, VV_HOME, 0);
    NEAR(rect_of(ui, "one").w, 100);
    key(ui, VV_LEFT, 0);
    CHECK(rect_of(ui, "one").w < 0);
    key(ui, VV_ENTER, 0);
    NEAR(rect_of(ui, "one").w, 100);
    key(ui, VV_ENTER, 0);
    CHECK(rect_of(ui, "one").w < 0 && rect_of(ui, "two").w > 0);
    split.closed = VV_SPLIT_SECOND;
    settle(ui);
    CHECK(rect_of(ui, "two").w < 0);
    split.closed = VV_SPLIT_NONE;
    settle(ui);
    CHECK(rect_of(ui, "two").w > 0 && idle(ui));
}

static VividPaneGroup group;
static VividPanes *panes;
static unsigned built[64];
static bool agrees;

static void content(Vivid *ui, VividId parent, uint64_t item, void *data) {
    CHECK(data == &group && item < 64);
    built[item]++;
    unsigned *kept = vivid_state(ui, vivid_subkey(ui->nodes[parent].key, "kept"), sizeof(*kept), NULL);
    if (kept && !*kept) *kept = (unsigned)item + 1;
    CHECK(kept && *kept == item + 1);
    Column(.id = vivid_indexkey(77, item), .width = VV_FILL, .height = VV_FILL)
        PushButton(vivid_format(ui, "Button %u", (unsigned)item),
            .key = vivid_format(ui, "button%u", (unsigned)item));
}

static void tab(Vivid *ui, uint64_t item, VividTab *t, void *data) {
    (void)data;
    t->label = vivid_format(ui, "Item %u", (unsigned)item);
    t->fixed = item == 9;
}

static bool heard(Vivid *ui, const VividEvent *e, void *context) {
    note(ui, e, context);
    if (e->kind == VV_DISMISS && agrees) vivid_panes_close(panes, (uint64_t)e->index);
    if (e->kind == VV_PRESS) vivid_panes_open(panes, 40, (VividPane)e->index);
    return true;
}

static void group_scene(Vivid *ui, VividId parent) {
    VividPaneGroup p = group;
    memset(built, 0, sizeof(built));
    p.key = "group";
    p.panes = panes;
    p.on = heard;
    p.content = content;
    p.tab = tab;
    p.data = &group;
    VV_INSIDE(vivid_panegroup(ui, parent, p)) {}
}

static VividKey tab_key(uint64_t item) {
    return vivid_indexkey(vivid_subkey(vivid_key("group"), "tab"), item);
}

static VividKey pane_key(const char *part, uint64_t item) {
    return vivid_subkey(vivid_indexkey(vivid_subkey(vivid_key("group"), "pane"),
        vivid_panes_find(panes, item)), part);
}

static VividRect body(Vivid *ui, uint64_t item) { return at(ui, vivid_indexkey(77, item)); }
static void begin(Vivid *ui, const char *layout, VividPaneGroup options) {
    vivid_panes_free(panes);
    panes = loaded(layout);
    group = options;
    agrees = true;
    stage(ui, group_scene);
}

static void drag(Vivid *ui, uint64_t item, VividRect to, float x, float y) {
    const VividRect r = at(ui, tab_key(item));
    down(ui, r.x + 10, r.y + 10);
    move(ui, r.x + 16, r.y + 14);
    move(ui, to.x + to.w * x, to.y + to.h * y);
    up(ui, to.x + to.w * x, to.y + to.h * y);
}

static void tabs(Vivid *ui) {
    begin(ui, "h0.5(p0@1,2,3|p0@4,9)", (VividPaneGroup){0});
    CHECK(idle(ui) && built[1] == 1 && built[4] == 1 && !built[2] && !built[9]);
    NEAR(at(ui, pane_key("bar", 1)).h, 28);
    NEAR(body(ui, 1).w, 297);
    NEAR(body(ui, 1).h, 372);
    click_at(ui, tab_key(2));
    CHECK(sent[VV_CHANGE] == 1 && last.kind == VV_CHANGE && last.index == 2 && built[2] && !built[1]);
    click_at(ui, tab_key(9));
    CHECK(sent[VV_CHANGE] == 2 && sent[VV_FOCUS] == 1 &&
        vivid_panes_focused(panes) == vivid_panes_find(panes, 9));
    SAME(panes, "h0.5(p1@1,2,3|p1@4,9)");
    key(ui, VV_HOME, 0);
    CHECK(shown(panes) == 4 && vivid_key_focused(ui, tab_key(4)));
    key(ui, VV_LEFT, 0);
    CHECK(shown(panes) == 9);
    forget();
    key(ui, VV_DELETE, 0);
    CHECK(!sent[VV_DISMISS]);
    click_at(ui, tab_key(3));
    key(ui, VV_DELETE, 0);
    CHECK(sent[VV_DISMISS] == 1 && last.index == 3 && !strcmp(last.text, "Item 3") && shown(panes) == 2);
    CHECK(vivid_key_focused(ui, tab_key(2)));
    agrees = false;
    key(ui, VV_DELETE, 0);
    CHECK(vivid_panes_find(panes, 2) && vivid_key_focused(ui, tab_key(2)));
    agrees = true;
    const VividRect one = at(ui, tab_key(1));
    pointer(ui, VV_POINTER_DOWN, one.x + 10, 10, VV_MIDDLE, 1);
    CHECK(!vivid_panes_find(panes, 1));
    click_at(ui, vivid_subkey(tab_key(2), "close"));
    CHECK(vivid_panes_count(panes) == 1 && shown(panes) == 9 && built[9] == 1);
    NEAR(body(ui, 9).w, 600);
    vivid_panes_activate(panes, 4);
    forget();
    pointer(ui, VV_POINTER_DOWN, at(ui, tab_key(9)).x + 10, 10, VV_SECONDARY, 1);
    CHECK(sent[VV_MENU] == 1 && sent[VV_CHANGE] == 1 && last.index == 9 && last.y == 10 && shown(panes) == 9);
    click_at(ui, pane_key("add", 9));
    CHECK(sent[VV_PRESS] == 1 && shown(panes) == 40 && built[40]);
    CHECK(vivid_panes_close(panes, 4) && vivid_panes_close(panes, 9) && vivid_panes_close(panes, 40));
    settle(ui);
    CHECK(idle(ui));
    click_at(ui,
        vivid_subkey(vivid_indexkey(vivid_subkey(vivid_key("group"), "pane"), vivid_panes_focused(panes)),
        "add"));
    SAME(panes, "p0@40");
}

static void focusing(Vivid *ui) {
    begin(ui, "h0.5(p0@1|p0@2)", (VividPaneGroup){0});
    const VividRect r = body(ui, 2);
    down(ui, r.x + 200, r.y + 300);
    up(ui, r.x + 200, r.y + 300);
    CHECK(shown(panes) == 2 && sent[VV_FOCUS] == 1 && last.index == (int64_t)vivid_panes_find(panes, 2));
    CHECK(vivid_focus(ui, "button1"));
    frame(ui);
    CHECK(shown(panes) == 1 && sent[VV_FOCUS] == 2);
    vivid_panes_zoom(panes, true);
    settle(ui);
    CHECK(body(ui, 2).w < 0 && idle(ui));
    NEAR(body(ui, 1).w, 600);
    vivid_panes_focus_side(panes, VV_PANE_RIGHT);
    settle(ui);
    NEAR(body(ui, 2).w, 600);
    vivid_panes_zoom(panes, false);
    settle(ui);
    NEAR(body(ui, 2).w, 297);
}

static unsigned color_at(const Vivid *ui, float x, float y) {
    enum { W = 600, H = 400 };
    static uint8_t pixels[W * H * 4];
    vv_raster(ui, pixels, W, H);
    const uint8_t *p = pixels + ((size_t)y * W + (size_t)x) * 4;
    return (unsigned)p[0] << 16 | (unsigned)p[1] << 8 | p[2];
}

static void marking(Vivid *ui) {
    begin(ui, "h0.5(p0@1,2|p0@3)", (VividPaneGroup){0});
    const VividRect r = body(ui, 3), from = at(ui, tab_key(1));
    const float left = r.x + 60, right = r.x + r.w - 60, y = r.y + 200;
    const unsigned plain = color_at(ui, left, y);
    CHECK(plain == color_at(ui, right, y));
    down(ui, from.x + 10, from.y + 10);
    move(ui, r.x + r.w - 5, y);
    CHECK(color_at(ui, left, y) == plain && color_at(ui, right, y) != plain);
    move(ui, r.x + r.w / 2, y - 50);
    CHECK(color_at(ui, left, y) != plain && color_at(ui, right, y) != plain);
    move(ui, body(ui, 1).x + 140, y);
    CHECK(color_at(ui, left, y) == plain && color_at(ui, 60, y) == plain);
    key(ui, VV_ESCAPE, 0);
    up(ui, 10, y);
    CHECK(color_at(ui, left, y) == plain && color_at(ui, right, y) == plain);
}

static void dragging(Vivid *ui) {
    begin(ui, "h0.5(p0@1,2,3|p0@4,5)", (VividPaneGroup){0});
    VividRect r = at(ui, tab_key(3));
    drag(ui, 1, r, 0.9f, 0.5f);
    SAME(panes, "h0.5(p2@2,3,1|p0@4,5)");
    CHECK(sent[VV_DRAG] == 1 && last.index == 1 && last.value == 0 && !sent[VV_CHANGE]);
    drag(ui, 1, at(ui, tab_key(5)), 0.2f, 0.5f);
    SAME(panes, "h0.5(p1@2,3|p1@4,1,5)");
    CHECK(shown(panes) == 1);
    drag(ui, 1, at(ui, tab_key(4)), 0.9f, 0.5f);
    SAME(panes, "h0.5(p1@2,3|p1@4,1,5)");
    drag(ui, 2, at(ui, pane_key("body", 4)), 0.5f, 0.5f);
    SAME(panes, "h0.5(p0@3|p3@4,1,5,2)");
    drag(ui, 2, at(ui, pane_key("body", 4)), 0.5f, 0.5f);
    SAME(panes, "h0.5(p0@3|p3@4,1,5,2)");
    drag(ui, 5, at(ui, pane_key("body", 4)), 0.5f, 0.95f);
    SAME(panes, "h0.5(p0@3|v0.5(p2@4,1,2|p0@5))");
    CHECK(body(ui, 5).y > 200 && shown(panes) == 5);
    drag(ui, 5, at(ui, pane_key("body", 3)), 0.05f, 0.5f);
    SAME(panes, "h0.5(h0.5(p0@5|p0@3)|p2@4,1,2)");
    drag(ui, 3, at(ui, pane_key("body", 3)), 0.5f, 0.05f);
    SAME(panes, "h0.5(h0.5(p0@5|p0@3)|p2@4,1,2)");
    drag(ui, 4, at(ui, pane_key("body", 3)), 0.5f, 0.05f);
    SAME(panes, "h0.5(h0.5(p0@5|v0.5(p0@4|p0@3))|p1@1,2)");
    settle(ui);
    CHECK(idle(ui));

    drag(ui, 4, at(ui, pane_key("bar", 1)), 0.7f, 0.5f);
    SAME(panes, "h0.5(h0.5(p0@5|p0@3)|p2@1,2,4)");
    r = at(ui, tab_key(1));
    down(ui, r.x + 5, r.y + 5);
    move(ui, 100, 200);
    CHECK(vivid_dragging(ui, NULL, NULL, NULL));
    key(ui, VV_ESCAPE, 0);
    up(ui, 100, 200);
    SAME(panes, "h0.5(h0.5(p0@5|p0@3)|p2@1,2,4)");
    drag(ui, 1, (VividRect){0, 0, 0, 0}, 0, 0);
    forget();
    drag(ui, 1, (VividRect){-300, 200, 0, 0}, 0, 0);
    CHECK(!sent[VV_DROP] && !sent[VV_DRAG] && vivid_panes_find(panes, 1));
}

static void sides(void) {
    const VividRect r = {100, 100, 400, 200};
    static const struct { float x, y; VividPaneSide side; } points[] = {
        {300, 200, VV_PANE_CENTER}, {110, 200, VV_PANE_LEFT}, {490, 200, VV_PANE_RIGHT},
        {300, 110, VV_PANE_UP}, {300, 290, VV_PANE_DOWN}, {157, 200, VV_PANE_CENTER},
        {155, 200, VV_PANE_LEFT}, {130, 105, VV_PANE_UP}, {105, 130, VV_PANE_LEFT}, {50, 200, VV_PANE_CENTER},
    };
    for (size_t i = 0; i < sizeof(points) / sizeof(*points); ++i)
        CHECK(vv_drop_side(r, (VividPoint){points[i].x, points[i].y}) == points[i].side);
}

static void tearing(Vivid *ui) {
    begin(ui, "h0.5(p0@1,2|p0@3)", (VividPaneGroup){.tear_off = true, .margin = {60, 60, 60, 60}});
    drag(ui, 3, (VividRect){900, 150, 0, 0}, 0, 0);
    CHECK(sent[VV_DROP] == 1 && !vivid_panes_find(panes, 3) && vivid_panes_count(panes) == 1);
    CHECK(last.kind == VV_FOCUS || last.kind == VV_DROP);
    forget();
    drag(ui, 1, (VividRect){-1, -1, 0, 0}, 0, 0);
    drag(ui, 1, (VividRect){200, -1e6f, 0, 0}, 0, 0);
    drag(ui, 1, (VividRect){200, 50, 0, 0}, 0, 0);
    CHECK(!sent[VV_DROP] && vivid_panes_find(panes, 1));
    VividRect r = at(ui, tab_key(1));
    down(ui, r.x + 5, r.y + 5);
    move(ui, 300, 5);
    key(ui, VV_ESCAPE, 0);
    up(ui, 300, 5);
    CHECK(!sent[VV_DROP] && vivid_panes_find(panes, 1));
    drag(ui, 1, (VividRect){300, 5, 0, 0}, 0, 0);
    CHECK(sent[VV_DROP] == 1 && last.index == 1 && last.x == 300 && last.y == 5 &&
        !strcmp(last.text, "Item 1"));
    drag(ui, 2, (VividRect){300, 5, 0, 0}, 0, 0);
    CHECK(sent[VV_DROP] == 1);
    SAME(panes, "p0@2");
}

static void carrying(Vivid *ui) {
    begin(ui, "h0.5(p0@1,2|p0@3)", (VividPaneGroup){0});
    click_at(ui, tab_key(1));
    forget();
    key(ui, VV_LEFT, VV_ALT);
    CHECK(!sent[VV_DRAG]);
    key(ui, VV_RIGHT, VV_ALT);
    SAME(panes, "h0.5(p1@2,1|p0@3)");
    CHECK(sent[VV_DRAG] == 1 && vivid_key_focused(ui, tab_key(1)));
    key(ui, VV_RIGHT, VV_ALT);
    CHECK(sent[VV_DRAG] == 1);
    key(ui, VV_RIGHT, VV_ALT | VV_SHIFT);
    SAME(panes, "h0.5(p0@2|p1@3,1)");
    CHECK(vivid_key_focused(ui, tab_key(1)) && sent[VV_FOCUS] == 1);
    key(ui, VV_DOWN, VV_ALT | VV_SHIFT);
    SAME(panes, "h0.5(p0@2|v0.5(p0@3|p0@1))");
    key(ui, VV_DOWN, VV_ALT | VV_SHIFT);
    SAME(panes, "h0.5(p0@2|v0.5(p0@3|p0@1))");
    CHECK(vivid_key_focused(ui, tab_key(1)));
}

static void dividing(Vivid *ui) {
    begin(ui, "v0.5(p0@1|h0.5(p0@2|p0@3))", (VividPaneGroup){0});
    const VividPane root = vv_cell_of(panes, panes->root)->name,
        inner = vv_cell_of(panes, vv_cell_of(panes, panes->root)->second)->name;
    const VividKey line = vivid_indexkey(vivid_subkey(vivid_key("group"), "divider"), root),
        other = vivid_indexkey(vivid_subkey(vivid_key("group"), "divider"), inner);
    const VividRect r = at(ui, line);
    CHECK(r.h == 6 && r.w == 600 && at(ui, other).w == 6);
    down(ui, 300, r.y + 5);
    move(ui, 300, r.y + 5 + 39.4f);
    move(ui, 300, r.y + 5 + 78.8f);
    CHECK(!sent[VV_DRAG]);
    up(ui, 300, r.y + 5 + 78.8f);
    CHECK(sent[VV_DRAG] == 1 && last.value == 1);
    SAME(panes, "v0.7(p0@1|h0.5(p0@2|p0@3))");
    down(ui, 300, at(ui, line).y + 3);
    move(ui, 300, 5000);
    up(ui, 300, 5000);
    SAME(panes, "v0.9(p0@1|h0.5(p0@2|p0@3))");
    pointer(ui, VV_POINTER_DOWN, 300, at(ui, line).y + 3, VV_PRIMARY, 2);
    up(ui, 300, 203);
    SAME(panes, "v0.5(p0@1|h0.5(p0@2|p0@3))");
    click_at(ui, other);
    forget();
    key(ui, VV_RIGHT, 0);
    CHECK(sent[VV_DRAG] == 1);
    NEAR(body(ui, 2).w, 313);
    key(ui, VV_UP, 0);
    CHECK(sent[VV_DRAG] == 1);
    key(ui, VV_HOME, 0);
    SAME(panes, "v0.5(p0@1|h0.1(p0@2|p0@3))");
    key(ui, VV_END, 0);
    SAME(panes, "v0.5(p0@1|h0.9(p0@2|p0@3))");
    key(ui, VV_ENTER, 0);
    SAME(panes, "v0.5(p0@1|h0.5(p0@2|p0@3))");
}

static void options(Vivid *ui) {
    begin(ui, "h0.5(p0@1|v0.5(p0@2|p0@3))", (VividPaneGroup){.titlebar = true, .leading = 80, .trailing = 50,
        .tab_height = 36, .no_add = true, .no_close = true, .no_move = true});
    NEAR(at(ui, tab_key(1)).x, 80);
    NEAR(at(ui, tab_key(2)).x, 303);
    NEAR(at(ui, pane_key("bar", 2)).h, 36);
    CHECK(vv_area(ui, 20, 10) == VV_AREA_DRAG && vv_area(ui, 280, 10) == VV_AREA_DRAG &&
        vv_area(ui, 500, 10) == VV_AREA_DRAG && vv_area(ui, 590, 10) == VV_AREA_DRAG);
    CHECK(vv_area(ui, 90, 10) == VV_AREA_NONE && vv_area(ui, 500,
        at(ui, pane_key("bar", 3)).y + 10) == VV_AREA_NONE);
    CHECK(at(ui, pane_key("add", 1)).w < 0 && at(ui, vivid_subkey(tab_key(1), "close")).w < 0);
    drag(ui, 1, body(ui, 2), 0.5f, 0.5f);
    SAME(panes, "h0.5(p0@1|v0.5(p0@2|p0@3))");
    begin(ui, "h0.5(p0@1,4|v0.5(p0@2|p0@3))", (VividPaneGroup){.disabled = true, .tear_off = true});
    const VividRect r = at(ui, tab_key(4));
    down(ui, r.x + 10, r.y + 10);
    up(ui, r.x + 10, r.y + 10);
    drag(ui, 1, body(ui, 2), 0.5f, 0.5f);
    CHECK(!sent[VV_CHANGE] && !sent[VV_DRAG] && !sent[VV_FOCUS]);
    SAME(panes, "h0.5(p0@1,4|v0.5(p0@2|p0@3))");

    begin(ui, "h0.4(p11@1,2,3,4,5,6,7,8,10,11,12,13|p0@20)", (VividPaneGroup){0});
    const VividRect bar = at(ui, pane_key("bar", 1)), shown_ = at(ui, tab_key(13));
    CHECK(idle(ui) && shown_.x >= bar.x && shown_.x + shown_.w <= bar.x + bar.w);
    click_at(ui, pane_key("more", 1));
    settle(ui);
    key(ui, VV_HOME, 0);
    key(ui, VV_ENTER, 0);
    settle(ui);
    CHECK(shown(panes) == 1 && at(ui, tab_key(1)).x >= bar.x - 0.5f && idle(ui));
    begin(ui, "p0@1", (VividPaneGroup){0});
    group.panes = NULL;
    VividPanes *mine = panes;
    panes = NULL;
    settle(ui);
    CHECK(body(ui, 1).w < 0);
    panes = mine;
}

static void fuzz(Vivid *ui) {
    begin(ui, "h0.5(p0@1,2,3|v0.5(p0@4,5|p0@6,7,8))", (VividPaneGroup){.tear_off = true,
        .margin = {30, 30, 30, 30}});
    for (int i = 0; i < 3000; ++i) {
        const float x = (float)any(640) - 20, y = any(3) ? (float)any(440) - 20 : 45;
        switch (any(5)) {
            case 0: down(ui, x, y); break;
            case 1: case 2: move(ui, x, y); break;
            case 3: up(ui, x, y); break;
            default:
                key(ui, (VividKeyboardKey[]){VV_LEFT, VV_RIGHT, VV_UP, VV_DOWN, VV_TAB, VV_ESCAPE, VV_HOME,
                    VV_ENTER}[any(8)], any(3) ? VV_ALT | VV_SHIFT : 0);
            break;
        }
        if (vivid_panes_count(panes) < 2) vivid_panes_split(panes, 0, VV_PANE_RIGHT, 1 + any(30));
        if (any(9) == 0) vivid_panes_open(panes, 1 + any(30), vivid_panes_at(panes, any(4)));
        sound(panes);
    }
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_UP, .button = VV_PRIMARY});
    vivid_blur(ui);
    settle(ui);
    CHECK(!vivid_dragging(ui, NULL, NULL, NULL));
}

static void joining(void) {
    VividPanes *a = loaded("h0.3(p0@1,2|p0@3)"), *b = loaded("v0.25(p1@10,11|h0.6(p0@12|p0@13))");
    CHECK(vivid_panes_activate(b, 12) && vivid_panes_join(a, vivid_panes_find(a, 3), VV_PANE_UP, b));
    CHECK(!strcmp(text_of(a), "h0.3(p0@1,2|v0.5(v0.25(p1@10,11|h0.6(p0@12|p0@13))|p0@3))"));
    CHECK(vivid_panes_focused(a) == vivid_panes_find(a, 12) && !strcmp(text_of(b), "p0@"));
    sound(a);
    sound(b);
    CHECK(!vivid_panes_join(a, 0, VV_PANE_LEFT, b) && vivid_panes_join(b, 0, VV_PANE_LEFT, a));
    CHECK(!strcmp(text_of(b), "h0.3(p0@1,2|v0.5(v0.25(p1@10,11|h0.6(p0@12|p0@13))|p0@3))") &&
        vivid_panes_count(a) == 1);
    sound(b);
    CHECK(vivid_panes_open(a, 13, 0) && !vivid_panes_join(b, 0, VV_PANE_LEFT, a));
    CHECK(vivid_panes_close(a, 13) && vivid_panes_open(a, 99, 0));
    CHECK(!vivid_panes_join(b, 0, VV_PANE_CENTER, a) && !vivid_panes_join(b, 0, (VividPaneSide)9, a) &&
        !vivid_panes_join(b, 12345, VV_PANE_LEFT, a));
    CHECK(!vivid_panes_join(b, 0, VV_PANE_LEFT, b) && !vivid_panes_join(NULL, 0, VV_PANE_LEFT, a) &&
        !vivid_panes_join(b, 0, VV_PANE_LEFT, NULL));
    for (uint64_t i = 100; vivid_panes_split(b, 0, VV_PANE_RIGHT, i); ++i) {}
    CHECK(!vivid_panes_join(b, 0, VV_PANE_LEFT, a) && vivid_panes_find(a, 99) &&
        vivid_panes_join(b, vivid_panes_find(b, 1), VV_PANE_LEFT, a));
    sound(b);
    vivid_panes_free(a);
    vivid_panes_free(b);
}

static void areas(Vivid *ui) {
    begin(ui, "h0.3(p0@1,2|v0.6(p0@3|p0@4))", (VividPaneGroup){0});
    const VividRect all = at(ui, vivid_key("group"));
    CHECK(all.w > 0 && vivid_panes_count(panes) == 3);
    for (size_t i = 0; i < 3; ++i) {
        const VividPane name = vivid_panes_at(panes, i);
        const VividRect r = vivid_panes_rect(panes, name, all, 6),
            s = at(ui, vivid_indexkey(vivid_subkey(vivid_key("group"), "pane"), name));
        CHECK(fabsf(r.x - s.x) < 1 && fabsf(r.y - s.y) < 1 && fabsf(r.w - s.w) < 1.01f &&
            fabsf(r.h - s.h) < 1.01f);
    }
    VividPaneDivider d[4];
    CHECK(vivid_panes_dividers(panes, d, 4) == 2);
    for (size_t i = 0; i < 2; ++i) {
        const VividRect r = vivid_panes_rect(panes, d[i].id, all, 6),
            s = at(ui, vivid_indexkey(vivid_subkey(vivid_key("group"), "divider"), d[i].id));
        CHECK(fabsf(r.x - s.x) < 1 && fabsf(r.y - s.y) < 1 && fabsf(r.w - s.w) < 1.01f &&
            fabsf(r.h - s.h) < 1.01f);
    }
    const VividRect tiny = vivid_panes_rect(panes, vivid_panes_find(panes, 4), (VividRect){0, 0, 3, 3}, 6);
    CHECK(tiny.w >= 0 && tiny.h >= 0 && tiny.x + tiny.w <= 3.01f &&
        vivid_panes_rect(panes, 0, all, NAN).w > 0);
    vivid_panes_zoom(panes, true);
    CHECK(vivid_panes_rect(panes, 0, all, 6).w == all.w && !vivid_panes_rect(panes, d[0].id, all, 6).w);
    vivid_panes_zoom(panes, false);
    CHECK(!vivid_panes_rect(panes, 12345, all, 6).w && !vivid_panes_rect(NULL, 0, all, 6).w);
}

int main(void) {
    joining();
    model();
    walking();
    saving();
    chance();
    dividers();
    sides();
    const VividApp app = {.view = view};
    Vivid *ui = vivid_create(&app, NULL);
    frame(ui);
    splitting(ui);
    closing(ui);
    tabs(ui);
    focusing(ui);
    marking(ui);
    dragging(ui);
    tearing(ui);
    carrying(ui);
    dividing(ui);
    options(ui);
    areas(ui);
    fuzz(ui);
    CHECK(!vivid_stats(ui).overflow);
    vivid_destroy(ui);
    vivid_panes_free(panes);
    return REPORT("Panes");
}
