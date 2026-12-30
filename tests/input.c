#include "check.h"

typedef struct {
    unsigned kinds[VV_EVENT_KINDS], front, back;
    VividEvent last;
    char text[256];
    unsigned scene;
    bool refuse;
} State;

static bool update(void *data, VividEvent e) {
    State *s = data;
    s->kinds[e.kind]++;
    s->last = e;
    snprintf(s->text, sizeof(s->text), "%s", e.text ? e.text : "");
    if (e.kind == VV_PRESS && e.action == 1) s->back++;
    if (e.kind == VV_PRESS && e.action == 2) s->front++;
    return true;
}

static bool inner(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui;
    unsigned *seen = context;
    if (e->kind == VV_KEY_DOWN && e->keyboard == VV_ENTER) return ++seen[0], true;
    if (e->kind == VV_KEY_DOWN && e->keyboard == VV_LEFT) seen[1]++;
    return false;
}

static void stop(Vivid *ui, VividId parent, const char *key, int index) {
    VV_NODE(ui, parent, .key = key, .focusable = true, .tab_index = index, .width = 20, .height = 9);
}

static unsigned seen[2];
static void view(Vivid *ui, const void *data) {
    const State *s = data;
    switch (s->scene) {
        case 0:
            VV_NODE(ui, VV_ROOT, .key = "back", .role = VV_BUTTON, .action = 1, .absolute = true,
                .width = 100, .height = 100);
            VV_NODE(ui, VV_ROOT, .key = "panel", .hit = VV_HIT_BLOCK, .absolute = true, .width = 50,
                .height = 100, .fill = VV_COLOR(0));
            VV_NODE(ui, VV_ROOT, .key = "ghost", .hit = VV_HIT_NONE, .absolute = true, .x = 50, .width = 50,
                .height = 100, .fill = VV_COLOR(0));
            break;
        case 1: {
            const VividId outer = VV_NODE(ui, VV_ROOT, .key = "outer", .role = VV_SCROLL, .keep_scroll = true,
                .width = 100, .height = 100);
            const VividId in = VV_NODE(ui, outer, .key = "in", .role = VV_SCROLL, .keep_scroll = true,
                .width = 100, .height = 50);
            VV_NODE(ui, in, .width = 10, .height = 80);
            VV_NODE(ui, outer, .key = "tall", .width = 10, .height = 200, .margin = {.top = 10});
            const VividId grid = VV_NODE(ui, VV_ROOT, .key = "grid", .role = VV_SCROLL, .flow = VV_GRID,
                .columns = 4, .keep_scroll = true, .absolute = true, .x = 200, .width = 100, .height = 100);
            for (unsigned i = 0; i < 8; ++i) VV_NODE(ui, grid, .id = vivid_indexkey(1, i), .height = 100);
            break;
        }
        case 2: {
            VV_NODE(ui, VV_ROOT, .key = "third", .role = VV_BUTTON, .action = 3, .tab_index = 1,
                .width = 50, .height = 20);
            VV_NODE(ui, VV_ROOT, .key = "first", .role = VV_BUTTON, .action = 1, .width = 50, .height = 20);
            VV_NODE(ui, VV_ROOT, .key = "never", .role = VV_BUTTON, .action = 1, .tab_index = -1,
                .width = 50, .height = 20);
            const VividId box = VV_NODE(ui, VV_ROOT, .key = "box", .scope = "panel",
                .handler = inner, .context = seen);
            const VividId in = VV_NODE(ui, box, .scope = "list");
            VV_NODE(ui, in, .key = "second", .focusable = true, .width = 50, .height = 20);
            break;
        }
        case 3:
            VV_NODE(ui, VV_ROOT, .key = "source", .drag = "card", .drag_data = (void *)s, .absolute = true,
                .width = 50, .height = 50);
            VV_NODE(ui, VV_ROOT, .key = "target", .accept = "card files", .action = 9, .index = 42,
                .absolute = true, .x = 100, .width = 50, .height = 50);
            VV_NODE(ui, VV_ROOT, .key = "wrong", .accept = "cards", .action = 9, .absolute = true, .x = 200,
                .width = 50, .height = 50);
            break;
        case 4:
            VV_NODE(ui, VV_ROOT, .key = "back", .role = VV_BUTTON, .action = 1, .absolute = true,
                .width = 300, .height = 300);
            VV_NODE(ui, VV_ROOT, .key = "menu", .layer = 1, .anchor = VV_AT_POINT, .x = 100, .y = 100,
                .width = 50, .height = 50, .action = 2, .role = VV_BUTTON,
                .listen = VV_LISTEN(VV_OUTSIDE) | VV_LISTEN(VV_DISMISS));
            break;
        case 5:
            VV_NODE(ui, VV_ROOT, .key = "tip", .tooltip = "Explains things", .width = 50, .height = 20);
            VV_NODE(ui, VV_ROOT, .key = "slide", .role = VV_SLIDER, .action = 7, .value = 0.5f,
                .width = 100, .height = 20);
            VV_NODE(ui, VV_ROOT, .key = "listen", .action = 8, .width = 50, .height = 20,
                .listen = VV_LISTEN(VV_MENU) | VV_LISTEN(VV_HOVER) |
                VV_LISTEN(VV_POINTER_DOWN) | VV_LISTEN(VV_DRAG));
            break;
        case 6: {
            static char *text;
            if (!text) { text = malloc(200001); memset(text, 'a', 200000); text[200000] = 0; }
            VV_TEXT(ui, VV_ROOT, text, .key = "long", .ink = VV_COLOR(0xffffff));
            break;
        }
        case 7:
            VV_NODE(ui, VV_ROOT, .key = "field", .role = VV_TEXTBOX, .text = "", .action = 4,
                .width = 100, .height = 20);
            break;
        case 8: {
            static const VividSpan spans[] = {{.start = 5, .end = 9, .action = 77}, {.start = 10,
                .end = 14, .action = 78}};
            VV_NODE(ui, VV_ROOT, .key = "linked", .text = "some link more words", .spans = spans,
                .span_count = 2, .absolute = true, .width = 300, .height = 20);
            if (!s->refuse)
                VV_NODE(ui, VV_ROOT, .key = "row", .action = 5, .index = 3, .listen = VV_LISTEN(VV_DRAG),
                    .absolute = true, .y = 100, .width = 50, .height = 20);
            VV_NODE(ui, VV_ROOT, .key = "plain", .role = VV_BUTTON, .action = 6, .absolute = true, .y = 150,
                .width = 50, .height = 20);
            break;
        }
        case 9: {
            stop(ui, VV_ROOT, "b", 0);
            const VividId late = VV_NODE(ui, VV_ROOT, .key = "late", .focusable = true, .tab_group = true,
                .tab_index = 2, .width = 9, .height = 9);
            stop(ui, late, "late2", 7);
            stop(ui, late, "late1", 1);
            const VividId early = VV_NODE(ui, VV_ROOT, .tab_group = true, .tab_index = 1);
            const VividId plain = VV_NODE(ui, early, .gap = 1);
            stop(ui, plain, "e2", 5);
            const VividId deep = VV_NODE(ui, early, .tab_group = true, .tab_index = 5);
            stop(ui, deep, "e4", 1);
            stop(ui, deep, "e3", 0);
            stop(ui, early, "e1", 3);
            stop(ui, early, "e5", 6);
            stop(ui, early, "skipped", -1);
            const VividId out = VV_NODE(ui, VV_ROOT, .tab_group = true, .tab_index = -1);
            const VividId in = VV_NODE(ui, out, .tab_group = true, .tab_index = 4);
            stop(ui, out, "out1", 0);
            stop(ui, in, "out2", 3);
            stop(ui, VV_ROOT, "c", 1);
            stop(ui, VV_ROOT, "a", 0);
            break;
        }
        case 10: {
            stop(ui, VV_ROOT, "page", 0);
            const VividId out = VV_NODE(ui, VV_ROOT, .tab_group = true, .tab_index = -1);
            const VividId dialog = VV_NODE(ui, out, .key = "dialog", .trap = true, .tab_group = true,
                .tab_index = VV_KEEP_FOCUS);
            stop(ui, dialog, "two", 1);
            stop(ui, dialog, "one", 0);
            break;
        }
        case 11: {
            stop(ui, VV_ROOT, "a", 2);
            stop(ui, VV_ROOT, "b", 0);
            stop(ui, VV_ROOT, "mid", -1);
            const VividId g = VV_NODE(ui, VV_ROOT, .tab_group = true, .tab_index = 1);
            stop(ui, g, "g3", 5);
            stop(ui, g, "g1", 1);
            stop(ui, g, "gm", -1);
            stop(ui, g, "g2", 3);
            const VividId out = VV_NODE(ui, VV_ROOT, .tab_group = true, .tab_index = -1);
            stop(ui, out, "o1", 0);
            stop(ui, out, "o2", -1);
            stop(ui, VV_ROOT, "c", 0);
            const VividId h = VV_NODE(ui, VV_ROOT, .key = "h", .focusable = true, .tab_group = true,
                .width = 9, .height = 9);
            stop(ui, h, "hm", -1);
            stop(ui, h, "h1", 0);
            stop(ui, h, "hn", -1);
            const VividId k = VV_NODE(ui, VV_ROOT, .tab_group = true);
            stop(ui, k, "km", -1);
            stop(ui, k, "k1", 0);
            const VividId empty = VV_NODE(ui, VV_ROOT, .tab_group = true);
            stop(ui, empty, "em", -1);
            const VividId row = VV_NODE(ui, VV_ROOT, .key = "row", .focusable = true,
                .tab_index = -1, .height = 9);
            stop(ui, row, "r1", 0);
            stop(ui, VV_ROOT, "end", -1);
            break;
        }
        default: break;
    }
}

static double now;
static void frame(Vivid *ui) { vivid_frame(ui, 400, 300, 1, now += 0.02); }
static void show(Vivid *ui, State *s, unsigned scene) {
    vivid_blur(ui);
    vivid_leave(ui);
    now += 10;
    *s = (State){.scene = scene};
    frame(ui);
    frame(ui);
    memset(s->kinds, 0, sizeof(s->kinds));
}

static void click(Vivid *ui, float x, float y, VividButton button, unsigned mods) {
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_MOVE, .x = x, .y = y, .modifiers = mods});
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = x, .y = y,
        .button = button, .modifiers = mods});
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_UP, .x = x, .y = y,
        .button = button, .modifiers = mods});
}

static void move(Vivid *ui, float x, float y) {
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_MOVE, .x = x, .y = y});
}

static float offset(Vivid *ui, const char *key) { return vivid_scroll_offset(ui, vivid_key(key)).y; }

static void pointers(Vivid *ui, State *s) {
    show(ui, s, 0);
    click(ui, 25, 50, VV_PRIMARY, 0);
    CHECK(s->back == 0);
    click(ui, 75, 50, VV_PRIMARY, VV_SHIFT);
    CHECK(s->back == 1 && s->last.modifiers == VV_SHIFT && s->last.clicks == 1 &&
        s->last.button == VV_PRIMARY);
    NEAR(s->last.x, 75);
    click(ui, 75, 50, VV_PRIMARY, 0);
    CHECK(s->last.clicks == 2);
    click(ui, 75, 50, VV_SECONDARY, 0);
    click(ui, 75, 50, VV_PRIMARY, 0);
    CHECK(s->last.clicks == 1);
    show(ui, s, 5);
    move(ui, 10, 50);
    CHECK(s->kinds[VV_HOVER] == 1 && s->last.value > 0);
    click(ui, 10, 50, VV_SECONDARY, 0);
    CHECK(s->kinds[VV_MENU] == 1);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = 10, .y = 50, .button = VV_PRIMARY});
    move(ui, 300, 250);
    CHECK(s->kinds[VV_DRAG] >= 1);
    NEAR(s->last.x, 300);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_UP, .x = 300, .y = 250, .button = VV_PRIMARY});
    vivid_leave(ui);
    CHECK(!vivid_hovered(ui, "listen"));
    vivid_pointer(ui, 80, 30, 1);
    CHECK(s->kinds[VV_CHANGE] == 1 && s->last.value > 0.7f);
    vivid_pointer(ui, 900, 30, -1);
    CHECK(s->last.kind == VV_CHANGE && s->last.value == 1);
    vivid_pointer(ui, 900, 30, 0);
    const unsigned changes = s->kinds[VV_CHANGE];
    vivid_pointer(ui, 20, 30, -1);
    CHECK(s->kinds[VV_CHANGE] == changes);
}

static void scrolling(Vivid *ui, State *s) {
    show(ui, s, 1);
    NEAR(vivid_scroll_limit(ui, vivid_key("grid")).y, 100);
    NEAR(vivid_scroll_limit(ui, vivid_key("in")).y, 30);
    vivid_scroll(ui, 250, 50, 0, 1e6f, 0);
    vivid_scroll(ui, 5, 20, 0, 30, 0);
    frame(ui);
    NEAR(offset(ui, "grid"), 100);
    NEAR(offset(ui, "in"), 30);
    NEAR(offset(ui, "outer"), 0);
    now += 2;
    frame(ui);
    vivid_scroll(ui, 5, 20, 0, 25, 0);
    frame(ui);
    NEAR(offset(ui, "outer"), 25);
    vivid_scroll_set(ui, vivid_key("outer"), (VividPoint){0, -50});
    frame(ui);
    frame(ui);
    NEAR(offset(ui, "outer"), 0);
    vivid_scroll(ui, NAN, 20, NAN, INFINITY, 0);
    frame(ui);
    CHECK(isfinite(offset(ui, "outer")));
}

static void focus(Vivid *ui, State *s) {
    show(ui, s, 2);
    vivid_keyboard(ui, VV_TAB, 0);
    CHECK(vivid_focused(ui, "first") && vivid_focus_visible(ui));
    vivid_keyboard(ui, VV_TAB, 0);
    CHECK(vivid_focused(ui, "second") && vivid_focus_within(ui, vivid_key("box")));
    memset(seen, 0, sizeof(seen));
    vivid_keyboard(ui, VV_ENTER, 0);
    CHECK(seen[0] == 1 && s->kinds[VV_KEY_DOWN] == 0);
    vivid_keyboard(ui, VV_LEFT, 0);
    CHECK(seen[1] == 1 && s->kinds[VV_KEY_DOWN] == 1 && !s->last.key);
    vivid_keyboard(ui, VV_TAB, 0);
    CHECK(vivid_focused(ui, "third"));
    vivid_keyboard(ui, VV_TAB, VV_SHIFT);
    CHECK(vivid_focused(ui, "second"));
}

static bool walks(Vivid *ui, const char *const *keys, unsigned count) {
    bool ok = true;
    for (unsigned i = 0; i < count; ++i) {
        vivid_keyboard(ui, VV_TAB, 0);
        ok &= vivid_focused(ui, keys[i]);
    }
    vivid_keyboard(ui, VV_TAB, 0);
    ok &= vivid_focused(ui, keys[0]);
    for (unsigned i = count; i--;) {
        vivid_keyboard(ui, VV_TAB, VV_SHIFT);
        ok &= vivid_focused(ui, keys[i]);
    }
    return ok;
}

static void groups(Vivid *ui, State *s) {
    static const char *const order[] = {"b", "a", "e1", "e2", "e3", "e4", "e5", "c",
        "late", "late1", "late2"};
    show(ui, s, 9);
    CHECK(walks(ui, order, sizeof(order) / sizeof(*order)));
    const VividRect r = rect_of(ui, "out2");
    vivid_pointer(ui, r.x + 2, r.y + 2, 1);
    vivid_pointer(ui, r.x + 2, r.y + 2, 0);
    CHECK(vivid_focused(ui, "out2") && vivid_focus(ui, "out1"));
    vivid_keyboard(ui, VV_TAB, 0);
    CHECK(vivid_focused(ui, "c"));
    CHECK(vivid_focus(ui, "skipped"));
    vivid_keyboard(ui, VV_TAB, 0);
    CHECK(vivid_focused(ui, "c"));
    show(ui, s, 10);
    static const char *const inside[] = {"one", "two"};
    CHECK(vivid_focused(ui, "one"));
    vivid_focus(ui, "two");
    CHECK(walks(ui, inside, 2));
}

static void shortcuts(Vivid *ui, State *s) {
    show(ui, s, 2);
    CHECK(vivid_bind(ui, "cmd-s", 100, NULL) && vivid_bind(ui, "cmd-k cmd-s", 101, NULL) &&
        vivid_bind(ui, "cmd-k", 102, NULL));
    CHECK(vivid_bind(ui, "cmd-s", 103, "panel > list") &&
        vivid_bind(ui, "cmd-s", 104, "missing || (panel && !panel)"));
    CHECK(!vivid_bind(ui, "cmd-", 1, NULL) && !vivid_bind(ui, "", 1, NULL) &&
        !vivid_bind(ui, "bogus-s", 1, NULL));
    frame(ui);
    CHECK(vivid_bind(ui, "cmd-k", 102, NULL) && vivid_bind(ui, "cmd-k cmd-s", 101, NULL) &&
        !vivid_changed(ui));
    CHECK(vivid_bind(ui, "fn-j", 105, NULL) && vivid_bind(ui, "fn-f5", 106, NULL));
    CHECK(!strcmp(vivid_shortcut(ui, 105), "Fn J") || !strcmp(vivid_shortcut(ui, 105), "Fn+J"));
    CHECK(vivid_keyboard(ui, 'j', VV_FUNCTION) && s->last.kind == VV_INVOKE && s->last.action == 105);
    CHECK(vivid_keyboard(ui, VV_F5, 0) && s->last.action == 106);
    CHECK(vivid_bind(ui, "fn-j", 107, NULL) && vivid_bind(ui, "fn-j", 105, NULL));
    CHECK(vivid_keyboard(ui, 'j', VV_FUNCTION) && s->last.action == 105);
    CHECK(!vivid_bind(ui, "cmd-s", 1, "a &&") && !vivid_bind(ui, "cmd-s", 1, "(a"));
    vivid_keyboard(ui, 's', VV_COMMAND);
    CHECK(s->last.kind == VV_INVOKE && s->last.action == 100);
    vivid_focus(ui, "second");
    vivid_keyboard(ui, 's', VV_COMMAND);
    CHECK(s->last.kind == VV_INVOKE && s->last.action == 103);
    s->kinds[VV_INVOKE] = 0;
    vivid_keyboard(ui, 'k', VV_COMMAND);
    CHECK(s->kinds[VV_INVOKE] == 0 && isfinite(vivid_deadline(ui)));
    vivid_keyboard(ui, 's', VV_COMMAND);
    CHECK(s->kinds[VV_INVOKE] == 1 && s->last.action == 101);
    vivid_keyboard(ui, 'k', VV_COMMAND);
    vivid_poll(ui, now += 2);
    CHECK(s->kinds[VV_INVOKE] == 2 && s->last.action == 102);
    const char *text = vivid_shortcut(ui, 101);
    CHECK(text && *text);
    vivid_unbind(ui, 100);
    CHECK(!vivid_shortcut(ui, 100));
    vivid_unbind_all(ui);
    char deep[4096];
    memset(deep, '(', sizeof(deep) - 1);
    deep[sizeof(deep) - 1] = 0;
    CHECK(!vivid_bind(ui, "cmd-s", 1, deep));
}

static void dragging(Vivid *ui, State *s) {
    show(ui, s, 3);
    move(ui, 20, 20);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = 20, .y = 20, .button = VV_PRIMARY});
    move(ui, 22, 20);
    CHECK(!vivid_dragging(ui, NULL, NULL, NULL));
    move(ui, 60, 20);
    VividKey source = 0;
    void *data = NULL;
    VividPoint at = {0};
    const char *kind = vivid_dragging(ui, &source, &data, &at);
    CHECK(kind && !strcmp(kind, "card") && source == vivid_key("source") && data == s);
    move(ui, 220, 20);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_UP, .x = 220, .y = 20, .button = VV_PRIMARY});
    CHECK(s->kinds[VV_DROP] == 0 && !vivid_dragging(ui, NULL, NULL, NULL));
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = 20, .y = 20, .button = VV_PRIMARY});
    move(ui, 60, 20);
    move(ui, 120, 20);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_UP, .x = 120, .y = 20, .button = VV_PRIMARY});
    CHECK(s->kinds[VV_DROP] == 1 && s->last.source == vivid_key("source") &&
        s->last.index == 42 && s->last.data == s);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = 20, .y = 20, .button = VV_PRIMARY});
    move(ui, 120, 20);
    vivid_keyboard(ui, VV_ESCAPE, 0);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_UP, .x = 120, .y = 20, .button = VV_PRIMARY});
    CHECK(s->kinds[VV_DROP] == 1);
    vivid_drag_files(ui, 120, 20, true);
    CHECK(vivid_drop_files(ui, 120, 20, "/a\n/b") && s->kinds[VV_FILES] == 1 &&
        s->last.key == vivid_key("target") && !strcmp(s->text, "/a\n/b"));
    vivid_drop_files(ui, 390, 290, "/c");
    CHECK(s->kinds[VV_FILES] == 2 && !s->last.key && !strcmp(s->text, "/c"));
}

static void layers(Vivid *ui, State *s) {
    show(ui, s, 4);
    click(ui, 120, 120, VV_PRIMARY, 0);
    CHECK(s->front == 1 && s->back == 0 && s->kinds[VV_OUTSIDE] == 0);
    click(ui, 20, 20, VV_PRIMARY, 0);
    CHECK(s->kinds[VV_OUTSIDE] == 1);
    vivid_keyboard(ui, VV_ESCAPE, 0);
    CHECK(s->kinds[VV_DISMISS] == 1);
}

static void tooltips(Vivid *ui, State *s) {
    show(ui, s, 5);
    const unsigned before = vivid_stats(ui).layers;
    move(ui, 10, 10);
    frame(ui);
    CHECK(vivid_stats(ui).layers == before && isfinite(vivid_deadline(ui)));
    now += 0.6;
    vivid_poll(ui, now);
    CHECK(vivid_changed(ui));
    frame(ui);
    CHECK(vivid_stats(ui).layers == before + 1);
    vivid_leave(ui);
    frame(ui);
    CHECK(vivid_stats(ui).layers == before);
}

static void storage(Vivid *ui, State *s) {
    show(ui, s, 6);
    CHECK(rect_of(ui, "long").h > 0 && !vivid_stats(ui).overflow);
}

static unsigned seed = 11;
static unsigned next(unsigned n) { seed = seed * 1103515245 + 12345; return (seed >> 16) % n; }

static void typing(Vivid *ui, State *s) {
    show(ui, s, 7);
    vivid_focus(ui, "field");
    CHECK(!vivid_keyboard(ui, 'h', 0) && !vivid_keyboard(ui, VV_SPACE, VV_SHIFT));
    CHECK(s->kinds[VV_KEY_DOWN] == 0 && vivid_text(ui, "h") && s->last.kind == VV_TEXT_INPUT);
    CHECK(vivid_keyboard(ui, VV_LEFT, 0) && s->last.key == vivid_key("field"));
    CHECK(!vivid_keyboard(ui, 'j', VV_COMMAND) && s->last.target == vivid_key("field"));
}

static VividPoint over(Vivid *ui, size_t byte) {
    const VividText t = {.text = "some link more words"};
    const VividRect r = vivid_text_caret(ui, &t, 300, byte);
    return (VividPoint){r.x + 2, r.y + 8};
}

static void press(Vivid *ui, VividPoint p, bool down) {
    vivid_mouse(ui, (VividPointer){.kind = down ? VV_POINTER_DOWN : VV_POINTER_UP, .x = p.x, .y = p.y,
        .button = VV_PRIMARY});
}

static void releases(Vivid *ui, State *s) {
    s->refuse = false;
    show(ui, s, 8);
    const VividPoint one = over(ui, 6), two = over(ui, 11), gap = over(ui, 16);
    press(ui, one, true);
    press(ui, one, false);
    CHECK(s->kinds[VV_PRESS] == 1 && s->last.action == 77 && s->last.index == 0);
    press(ui, gap, true); press(ui, one, false);
    press(ui, two, true); press(ui, one, false);
    press(ui, one, true); press(ui, gap, false);
    press(ui, (VividPoint){5, 155}, true); press(ui, one, false);
    CHECK(s->kinds[VV_PRESS] == 1);
    press(ui, (VividPoint){5, 105}, true);
    move(ui, 20, 110);
    CHECK(s->kinds[VV_DRAG] == 1 && !s->kinds[VV_POINTER_UP]);
    s->refuse = true;
    frame(ui);
    CHECK(!s->kinds[VV_POINTER_UP]);
    vivid_poll(ui, now);
    CHECK(s->kinds[VV_POINTER_UP] == 1 && s->last.action == 5 && s->last.index == 3 && s->last.x == 20);
    vivid_poll(ui, now);
    press(ui, (VividPoint){20, 110}, false);
    CHECK(s->kinds[VV_POINTER_UP] == 1);
    s->refuse = false;
}

static bool beside(Vivid *ui, const char *from, const char *before, const char *after) {
    bool ok = true;
    for (unsigned back = 0; back < 2; ++back) {
        const char *want = back ? before : after;
        if (!vivid_focus(ui, from)) return false;
        vivid_keyboard(ui, VV_TAB, back ? VV_SHIFT : 0);
        if (vivid_focused(ui, want)) continue;
        ok = false;
        fprintf(stderr, "%s from %s doesn't reach %s\n", back ? "Shift-Tab" : "Tab", from, want);
    }
    return ok;
}

static void neighbours(Vivid *ui, State *s) {
    show(ui, s, 11);
    static const char *const order[] = {"b", "c", "h", "h1", "k1", "r1", "g1", "g2", "g3", "a"};
    CHECK(walks(ui, order, sizeof(order) / sizeof(*order)));
    CHECK(beside(ui, "mid", "b", "g1"));
    CHECK(beside(ui, "gm", "g1", "g2"));
    CHECK(beside(ui, "o1", "g3", "c") && beside(ui, "o2", "g3", "c"));
    CHECK(beside(ui, "hm", "h", "h1") && beside(ui, "hn", "h1", "k1"));
    CHECK(beside(ui, "km", "h1", "k1") && beside(ui, "em", "k1", "r1"));
    CHECK(beside(ui, "row", "k1", "r1") && beside(ui, "end", "r1", "b"));
    show(ui, s, 2);
    CHECK(beside(ui, "never", "first", "second"));
}

static void noise(Vivid *ui, State *s) {
    static const float places[] = {0, 25, 75, 120, 220, 399, -5, 1e9f, NAN};
    for (unsigned i = 0; i < 60000; ++i) {
        const float x = places[next(9)], y = places[next(9)];
        switch (next(13)) {
            case 0: case 1: vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_MOVE, .x = x, .y = y}); break;
            case 2:
                vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = x, .y = y,
                    .button = (VividButton)(1 + next(5))});
            break;
            case 3:
                vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_UP, .x = x, .y = y,
                    .button = (VividButton)(1 + next(5))});
            break;
            case 4: vivid_scroll(ui, x, y, x, y, next(16)); break;
            case 5: vivid_keyboard(ui, (VividKeyboardKey)(next(300)), next(16)); break;
            case 6: vivid_text(ui, next(2) ? "x" : "\xf0\x9f\x98\x80\xff"); break;
            case 7: vivid_leave(ui); break;
            case 8: s->scene = next(12); vivid_wake(ui); break;
            case 9: vivid_drag_files(ui, x, y, next(2)); break;
            case 10: vivid_compose(ui, next(2) ? "abc" : "", next(9), next(9)); break;
            case 11: vivid_drop_files(ui, x, y, "/f"); break;
            default: now += next(3); vivid_poll(ui, now); frame(ui); break;
        }
    }
}

int main(void) {
    State s = {0};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, &s);
    CHECK(ui != NULL);
    pointers(ui, &s);
    scrolling(ui, &s);
    focus(ui, &s);
    groups(ui, &s);
    shortcuts(ui, &s);
    dragging(ui, &s);
    layers(ui, &s);
    tooltips(ui, &s);
    storage(ui, &s);
    typing(ui, &s);
    releases(ui, &s);
    neighbours(ui, &s);
    noise(ui, &s);
    vivid_destroy(ui);
    return REPORT("input");
}
