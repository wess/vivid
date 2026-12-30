#include "../../../src/kit/overlay/items.h"

static void strokes(Vivid *ui) {
#if defined(__APPLE__)
    CHECK(!strcmp(vv_strokes(ui, "cmd-shift-e"), "⇧⌘E") && !strcmp(vv_strokes(ui, "ctrl-k ctrl-s"), "⌃K ⌃S"));
#else
    CHECK(!strcmp(vv_strokes(ui, "cmd-shift-e"), "Ctrl+Shift+E") &&
        !strcmp(vv_strokes(ui, "alt-f4"), "Alt+F4"));
#endif
    CHECK(!strcmp(vv_strokes(ui, "\u2318D"), "\u2318D") &&
        !strcmp(vv_strokes(ui, "no such-key"), "no such-key"));
    CHECK(!*vv_strokes(ui, "") && !strcmp(vv_strokes(ui, "f12"), "F12"));
}

static void ask_menu(Vivid *ui, float x, float y) {
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = x, .y = y, .button = VV_SECONDARY});
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_UP, .x = x, .y = y, .button = VV_SECONDARY});
    frame(ui);
}

static void context(Vivid *ui, State *s) {
    enter(ui, s, (State){.scene = MENUS});
    const VividRect area = rect_of(ui, "area");
    CHECK(layers(ui) == 0);
    ask_menu(ui, area.x + 200, area.y + 60);
    CHECK(layers(ui) == 1);
    click(ui, area.x + 230, area.y + 60 + 50);
    CHECK(s->menus == 1 && s->order[0] == COPY && layers(ui) == 0);
    ask_menu(ui, area.x + 200, area.y + 60);
    key(ui, VV_DOWN);
    key(ui, VV_DOWN);
    key(ui, VV_RIGHT);
    CHECK(layers(ui) == 2);
    key(ui, VV_ENTER);
    CHECK(s->order[1] == MAIL && layers(ui) == 0);
    ask_menu(ui, area.x + 200, area.y + 60);
    ask_menu(ui, area.x + 20, area.y + 70);
    CHECK(layers(ui) == 1);
    click(ui, 630, 510);
    CHECK(layers(ui) == 0 && s->menus == 2);
    ask_menu(ui, area.x + 200, area.y - 20);
    CHECK(layers(ui) == 0);
    vivid_focus(ui, "inside");
    vivid_keyboard(ui, VV_F10, VV_SHIFT);
    frame(ui);
    CHECK(layers(ui) == 1 && !vivid_focused(ui, "inside"));
    key(ui, VV_ENTER);
    CHECK(s->order[2] == COPY && vivid_focused(ui, "inside"));
    vivid_keyboard(ui, VV_F10, VV_SHIFT);
    frame(ui);
    key(ui, VV_ESCAPE);
    CHECK(layers(ui) == 0 && vivid_focused(ui, "inside"));
    key(ui, VV_MENU_KEY);
    CHECK(layers(ui) == 1);
    s->off = true;
    frame(ui);
    CHECK(layers(ui) == 0);
    ask_menu(ui, area.x + 200, area.y + 60);
    CHECK(layers(ui) == 0);
}

static void contextcalls(Vivid *ui, State *s) {
    enter(ui, s, (State){.scene = MENUS});
    vivid_focus(ui, "inside");
    CHECK(!vivid_contextmenu_shown(ui, "area") && !vivid_contextmenu_close(ui, "area"));
    CHECK(vivid_contextmenu_show(ui, "area", (VividPoint){300, 200}) && vivid_contextmenu_shown(ui, "area"));
    frame(ui);
    const VividKey panel = vivid_indexkey(part("area", "panel"), 0);
    VividRect r = {0};
    CHECK(layers(ui) == 1 && vivid_rect(ui, panel, &r));
    NEAR(r.x, 300);
    NEAR(r.y, 200);
    key(ui, VV_ENTER);
    CHECK(s->order[0] == COPY && !vivid_contextmenu_shown(ui, "area") && vivid_focused(ui, "inside"));
    static const float widths[] = {120, 220, 420};
    for (int i = 0; i < 3; ++i) {
        s->value = widths[i];
        frame(ui);
        CHECK(vivid_contextmenu_show(ui, "area", (VividPoint){100, 100}));
        frame(ui);
        CHECK(vivid_rect(ui, panel, &r));
        NEAR(r.w, widths[i]);
        CHECK(vivid_contextmenu_close(ui, "area") && !vivid_contextmenu_close(ui, "area"));
        frame(ui);
        CHECK(layers(ui) == 0 && vivid_focused(ui, "inside"));
    }
    CHECK(!vivid_contextmenu_show(ui, "inside", (VividPoint){1, 1}) &&
        !vivid_contextmenu_show(ui, "nobody", (VividPoint){1, 1}));
    CHECK(!vivid_contextmenu_show(ui, "area", (VividPoint){NAN, 1}) &&
        !vivid_contextmenu_show(ui, NULL, (VividPoint){1, 1}));
    s->off = true;
    frame(ui);
    CHECK(!vivid_contextmenu_show(ui, "area", (VividPoint){1, 1}));
    s->off = false;
    frame(ui);
    CHECK(vivid_contextmenu_show(ui, "area", (VividPoint){1, 1}));
    s->scene = COVERS;
    for (int i = 0; i < 3; ++i) { frame(ui); vivid_contextmenu_shown(ui, "area"); }
    CHECK(!vivid_contextmenu_shown(ui, "area") && !vivid_contextmenu_close(ui, "area"));
    s->scene = MENUS;
    frame(ui);
    CHECK(layers(ui) == 0 && !vivid_contextmenu_shown(ui, "area"));
}

static VividKey bar_label(size_t i) { return vivid_indexkey(part("bar", "label"), i); }

static void queued(Vivid *ui, State *s) {
    enter(ui, s, (State){.scene = MENUS});
    const VividPoint first = middle(ui, bar_label(0)), third = middle(ui, bar_label(2));
    click(ui, first.x, first.y);
    vivid_keyboard(ui, VV_RIGHT, 0);
    vivid_keyboard(ui, VV_ENTER, 0);
    CHECK(s->order[0] == CUT);
    frame(ui);
    CHECK(layers(ui) == 0);
    click(ui, first.x, first.y);
    vivid_keyboard(ui, VV_RIGHT, 0);
    vivid_keyboard(ui, VV_LEFT, 0);
    vivid_keyboard(ui, VV_DOWN, 0);
    vivid_keyboard(ui, VV_RIGHT, 0);
    vivid_keyboard(ui, VV_ENTER, 0);
    CHECK(s->order[1] == MAIL);
    frame(ui);
    click(ui, first.x, first.y);
    vivid_pointer(ui, third.x, third.y, -1);
    vivid_keyboard(ui, VV_DOWN, 0);
    vivid_keyboard(ui, VV_ENTER, 0);
    CHECK(s->orders == 2);
    frame(ui);
    CHECK(layers(ui) == 1);
    key(ui, VV_DOWN);
    key(ui, VV_ENTER);
    CHECK(s->orders == 3 && s->order[2] == CUT);
}

static void menubar(Vivid *ui, State *s) {
    enter(ui, s, (State){.scene = MENUS});
    vivid_focus(ui, "input");
    frame(ui);
    VividPoint at = middle(ui, bar_label(0));
    move(ui, at.x, at.y);
    click(ui, at.x, at.y);
    CHECK(layers(ui) == 1);
    at = middle(ui, bar_label(2));
    move(ui, at.x, at.y);
    key(ui, VV_DOWN);
    key(ui, VV_ENTER);
    CHECK(s->order[0] == CUT && layers(ui) == 0 && vivid_focused(ui, "input"));
    at = middle(ui, bar_label(1));
    click(ui, at.x, at.y);
    CHECK(layers(ui) == 0);
    at = middle(ui, bar_label(3));
    click(ui, at.x, at.y);
    CHECK(s->order[1] == RUN && layers(ui) == 0);
    at = middle(ui, bar_label(0));
    click(ui, at.x, at.y);
    click(ui, at.x, at.y);
    CHECK(layers(ui) == 0);

    vivid_focus(ui, "inside");
    vivid_keyboard(ui, 'f', VV_ALT);
    frame(ui);
    CHECK(layers(ui) == 1);
    key(ui, VV_ENTER);
    CHECK(s->order[2] == OPEN && layers(ui) == 0);
    vivid_focus(ui, "inside");
    vivid_keyboard(ui, 'r', VV_ALT);
    frame(ui);
    CHECK(layers(ui) == 1);
    key(ui, VV_ENTER);
    CHECK(s->order[3] == CUT);
    frame(ui);

    vivid_focus(ui, "inside");
    vivid_keyboard(ui, 'f', VV_ALT);
    frame(ui);
    key(ui, VV_DOWN);
    key(ui, VV_RIGHT);
    CHECK(layers(ui) == 2);
    key(ui, VV_LEFT);
    CHECK(layers(ui) == 1);
    key(ui, VV_UP);
    key(ui, VV_RIGHT);
    key(ui, VV_ENTER);
    CHECK(s->order[0] == CUT && s->menus == 5);
    vivid_focus(ui, "inside");
    vivid_keyboard(ui, 'f', VV_ALT);
    frame(ui);
    key(ui, VV_LEFT);
    CHECK(layers(ui) == 0 && vivid_key_focused(ui, bar_label(3)));
    key(ui, VV_HOME);
    CHECK(vivid_key_focused(ui, bar_label(0)));
    key(ui, VV_RIGHT);
    CHECK(vivid_key_focused(ui, bar_label(2)));
    key(ui, VV_DOWN);
    CHECK(layers(ui) == 1);
    key(ui, VV_ESCAPE);
    CHECK(layers(ui) == 0);

    vivid_blur(ui);
    vivid_focus(ui, "input");
    frame(ui);
    vivid_modifiers(ui, VV_ALT);
    vivid_modifiers(ui, 0);
    frame(ui);
    CHECK(vivid_key_focused(ui, bar_label(0)) && layers(ui) == 0);
    vivid_modifiers(ui, VV_ALT);
    vivid_modifiers(ui, 0);
    frame(ui);
    CHECK(vivid_focused(ui, "input"));
    vivid_modifiers(ui, VV_ALT);
    vivid_modifiers(ui, VV_ALT | VV_SHIFT);
    vivid_modifiers(ui, VV_ALT);
    vivid_modifiers(ui, 0);
    CHECK(vivid_focused(ui, "input"));
    vivid_focus(ui, "inside");
    vivid_modifiers(ui, VV_ALT);
    vivid_keyboard(ui, 'z', VV_ALT);
    vivid_modifiers(ui, 0);
    CHECK(vivid_focused(ui, "inside"));
    vivid_focus(ui, "eats");
    vivid_modifiers(ui, VV_ALT);
    vivid_keyboard(ui, VV_DOWN, VV_ALT);
    vivid_modifiers(ui, 0);
    CHECK(vivid_focused(ui, "eats"));
    vivid_modifiers(ui, VV_ALT);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = 630, .y = 510,
        .button = VV_SECONDARY, .modifiers = VV_ALT});
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_UP, .x = 630, .y = 510,
        .button = VV_SECONDARY, .modifiers = VV_ALT});
    vivid_modifiers(ui, 0);
    CHECK(vivid_focused(ui, "eats"));
    vivid_modifiers(ui, VV_ALT);
    vivid_scroll(ui, 100, 100, 0, 5, VV_ALT);
    vivid_modifiers(ui, 0);
    CHECK(vivid_focused(ui, "eats"));
    vivid_modifiers(ui, VV_ALT);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_MOVE, .x = 600, .y = 500, .modifiers = VV_ALT});
    vivid_modifiers(ui, 0);
    CHECK(vivid_key_focused(ui, bar_label(0)));
    frame(ui);
    key(ui, VV_ESCAPE);
    CHECK(vivid_focused(ui, "eats"));
    vivid_focus(ui, "input");
    key(ui, VV_F10);
    CHECK(vivid_key_focused(ui, bar_label(0)));
    key(ui, VV_ESCAPE);
    CHECK(vivid_focused(ui, "input"));
    s->off = true;
    frame(ui);
    vivid_keyboard(ui, 'f', VV_ALT);
    frame(ui);
    vivid_blur(ui);
    CHECK(layers(ui) == 0 && idle(ui));
}
