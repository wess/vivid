#include "keys.h"

static void order(void) {
    State s;
    Vivid *ui = made(&s, "field");
    vivid_bind(ui, "cmd-s", SAVE, "editor");
    vivid_bind(ui, "cmd-s", OPEN, "pane");
    vivid_bind(ui, "cmd-s", SHUT, "window && !dialog");
    CHECK(vivid_keyboard(ui, 's', VV_COMMAND) && said(&s, "1"));
    vivid_bind(ui, "cmd-s", MOVE_ON, NULL);
    CHECK(vivid_keyboard(ui, 's', VV_COMMAND) && said(&s, "5"));
    s.takes = 1u << SHUT;
    CHECK(vivid_keyboard(ui, 's', VV_COMMAND) && said(&s, "5 1 2 3"));
    s.takes = 0;
    CHECK(!vivid_keyboard(ui, 's', VV_COMMAND) && said(&s, "5 1 2 3 key115"));
    vivid_bind(ui, "cmd-s", SAVE, "window");
    CHECK(!vivid_keyboard(ui, 's', VV_COMMAND) && said(&s, "5 1 2 3 key115"));
    CHECK(vv_refused(ui, SAVE) && vv_refused(ui, SHUT) && !vv_refused(ui, LOSE));
    vivid_bind(ui, "x", SAVE, "editor");
    types(ui, "xy");
    CHECK(said(&s, "1") && holds(&s, "xy"));
    s.takes = 1u << SAVE;
    types(ui, "x");
    CHECK(said(&s, "1") && holds(&s, "xy"));
    done(ui, &s);
}

static void depths(void) {
    const char *const path[] = {"a", "b", "a c", "d"};
    static const struct { const char *text; int depth; } all[] = {
        {NULL, 4}, {"a", 3}, {"b", 2}, {"d", 4}, {"e", -1}, {"a > c", 3}, {"b > a", 3}, {"d > a", -1},
        {"a > b > d", 4}, {"c > c", -1}, {"a && b", 3}, {"b && !e", 2}, {"b && !a", -1}, {"!e", 4},
        {"!a", -1}, {"b || e", 2}, {"b || a", 3}, {"b || !e", 4}, {"(b || a) && !e", 3}, {"!(a && e)", 4},
        {"!(!b)", 4}, {"a >", -1}, {"", -1},
    };
    for (size_t i = 0; i < sizeof(all) / sizeof(*all); ++i) {
        const int depth = vv_scope_depth(all[i].text, path, 4);
        if (depth != all[i].depth) fprintf(stderr, "%s: %d\n", all[i].text ? all[i].text : "none", depth);
        CHECK(depth == all[i].depth);
    }
    CHECK(vv_scope_depth("!a", path, 0) == 0 && vv_scope_depth("a", path, 0) == -1);
}

static void nothing(void) {
    State s;
    Vivid *ui = made(&s, "field");
    vivid_bind(ui, "cmd-s", SAVE, "window");
    vivid_bind(ui, "cmd-s", OPEN, "editor");
    CHECK(vivid_bind(ui, "cmd-s", VV_NO_ACTION, "pane"));
    s.takes = 0;
    CHECK(!vivid_keyboard(ui, 's', VV_COMMAND) && said(&s, "2 key115"));
    vivid_bind(ui, "cmd-s", VV_NO_ACTION, "editor && readonly");
    s.readonly = true;
    frame(ui);
    CHECK(!vivid_keyboard(ui, 's', VV_COMMAND) && said(&s, "key115"));
    CHECK(!vivid_keyboard(ui, 's', VV_COMMAND) && said(&s, "key115"));
    vivid_bind(ui, "cmd-s", SHUT, "editor");
    CHECK(!vivid_keyboard(ui, 's', VV_COMMAND) && said(&s, "3 key115"));
    s.takes = ~0u;
    vivid_bind(ui, "cmd-k cmd-s", SAVE, "pane");
    vivid_bind(ui, "cmd-k", OPEN, NULL);
    CHECK(vivid_keyboard(ui, 'k', VV_COMMAND) && said(&s, "") && ui->waiting.count == 1);
    vivid_keyboard(ui, 's', VV_COMMAND);
    CHECK(said(&s, "1"));
    vivid_bind(ui, "cmd-k cmd-s", VV_NO_ACTION, "editor");
    CHECK(vivid_keyboard(ui, 'k', VV_COMMAND) && said(&s, "2") && !ui->waiting.count);
    CHECK(!vivid_invoke(ui, VV_NO_ACTION));
    vivid_unbind(ui, VV_NO_ACTION);
    CHECK(vivid_keyboard(ui, 'k', VV_COMMAND) && said(&s, ""));
    done(ui, &s);
}

static void layouts(void) {
    State s;
    Vivid *ui = made(&s, "field");
    CHECK(vivid_bind(ui, "ctrl-ö", SAVE, NULL) && vivid_bind(ui, "ctrl-Ж", OPEN, NULL) &&
        vivid_bind(ui, "ctrl-ß ą", SHUT, NULL));
    CHECK(!vivid_bind(ui, "ctrl-öö", SAVE, NULL) && !vivid_bind(ui, "ctrl-\xc3", SAVE, NULL) &&
        !vivid_bind(ui, "ctrl-\xf0\x9f", SAVE, NULL));
    CHECK(vivid_keyboard(ui, vv_character(0xf6), VV_CONTROL) && said(&s, "1"));
    vivid_bind(ui, "ctrl-;", JUMP, NULL);
    CHECK(vivid_keystroke(ui, (VividKeystroke){.key = ';', .base = 0x436, .modifiers = VV_CONTROL}) &&
        said(&s, "4"));
    vivid_unbind(ui, JUMP);
    CHECK(vivid_keystroke(ui, (VividKeystroke){.key = ';', .base = 0x436, .modifiers = VV_CONTROL}) &&
        said(&s, "2"));
    vivid_keyboard(ui, vv_character(0xdf), VV_CONTROL);
    CHECK(vivid_keyboard(ui, vv_character(0x104), 0) && said(&s, "3"));
    CHECK(vv_character(0x105) == vv_character(0x104) && vv_character(0x105) != VV_F6 &&
        vv_character('A') == 'a' && !vv_character(0xf700) && !vv_character(7));
    vivid_focus(ui, "field");
    vivid_bind(ui, "ć x", SHUT, "editor");
    CHECK(vivid_keystroke(ui, (VividKeystroke){.base = 0x107, .text = "ć"}) &&
        !vivid_keystroke(ui, (VividKeystroke){.base = 0xe9, .text = "é"}));
    vivid_text(ui, "é");
    CHECK(holds(&s, "ćé"));
    CHECK(vivid_keyboard(ui, vv_character(0x107), VV_SHIFT) == false);
    vivid_unbind_all(ui);
    vivid_bind(ui, "cmd-/", SAVE, NULL);
    vivid_bind(ui, "cmd-plus", OPEN, NULL);
    const VividKeystroke slash = {.key = '7', .typed = '/', .position = '7',
        .modifiers = VV_COMMAND | VV_SHIFT};
    CHECK(vivid_keystroke(ui, slash) && said(&s, "1"));
    CHECK(vivid_keystroke(ui, (VividKeystroke){.key = '=', .typed = '+',
        .modifiers = VV_COMMAND | VV_SHIFT}) && said(&s, "2"));
    CHECK(!vivid_keystroke(ui, (VividKeystroke){.key = '7', .modifiers = VV_COMMAND | VV_SHIFT}) &&
        said(&s, "key55"));
    vivid_bind(ui, "/", SHUT, NULL);
    CHECK(!vivid_keystroke(ui, (VividKeystroke){.key = '7', .typed = '/', .text = "/",
        .modifiers = VV_SHIFT}));
    vivid_unbind_all(ui);
    CHECK(vivid_bind_with(ui, (VividBinding){.keys = "cmd-[", .action = SAVE, .position = true}));
    CHECK(vivid_keystroke(ui, (VividKeystroke){.base = 0xfc, .position = '[', .modifiers = VV_COMMAND}) &&
        said(&s, "1"));
    CHECK(!vivid_keystroke(ui, (VividKeystroke){.key = '[', .position = '5', .modifiers = VV_COMMAND}) &&
        said(&s, "key91"));
    CHECK(vivid_keyboard(ui, '[', VV_COMMAND) && said(&s, "1"));
    done(ui, &s);
}

static void arguments(void) {
    State s;
    Vivid *ui = made(&s, "field");
    CHECK(vivid_bind_with(ui, (VividBinding){.keys = "cmd-1", .action = OPEN, .argument = 1}));
    CHECK(vivid_bind_with(ui, (VividBinding){.keys = "cmd-2", .action = OPEN, .argument = INT64_MAX}));
    vivid_keyboard(ui, '1', VV_COMMAND);
    CHECK(s.last.action == OPEN && s.last.argument == 1);
    vivid_keyboard(ui, '2', VV_COMMAND);
    CHECK(s.last.argument == INT64_MAX);
    CHECK(vivid_bind_with(ui, (VividBinding){.keys = "cmd-1", .action = OPEN, .argument = 7}) &&
        ui->hub->binding_count == 2);
    vivid_keyboard(ui, '1', VV_COMMAND);
    CHECK(s.last.argument == 7 && vivid_invoke_with(ui, SAVE, -3) && s.last.argument == -3 &&
        vivid_invoke(ui, SAVE) && !s.last.argument);
    done(ui, &s);
}

static bool lists(Vivid *ui, VividBindingQuery q, const char *want) {
    VividBinding found[8];
    char text[256] = "";
    const size_t n = vivid_bindings(ui, q, found, 8);
    for (size_t i = 0; i < n && i < 8; ++i)
        snprintf(text + strlen(text), sizeof(text) - strlen(text), "%s%s=%u", i ? ", " : "",
            found[i].keys, found[i].action);
    if (strcmp(text, want)) fprintf(stderr, "lists \"%s\", not \"%s\"\n", text, want);
    return !strcmp(text, want) && vivid_bindings(ui, q, NULL, 0) == n && vivid_bindings(ui, q, found, 1) == n;
}

static void queries(void) {
    State s;
    Vivid *ui = made(&s, "field");
    vivid_bind(ui, "ctrl-k ctrl-s", SAVE, NULL);
    vivid_bind(ui, "ctrl-k ctrl-o", OPEN, "editor");
    vivid_bind(ui, "ctrl-k ctrl-x", SHUT, "other");
    vivid_bind(ui, "ctrl-s", SAVE, "pane");
    vivid_bind(ui, "ctrl-s", SHUT, "editor");
    vivid_bind(ui, "alt-shift-f5", SAVE, "other");
    vivid_bind(ui, "shift shift", MOVE_ON, NULL);
    vivid_bind(ui, "ctrl-é", MOVE_ON, NULL);
    CHECK(lists(ui, (VividBindingQuery){.action = SAVE}, "alt-shift-f5=1, ctrl-s=1, ctrl-k ctrl-s=1"));
    CHECK(lists(ui, (VividBindingQuery){.action = SAVE, .active = true}, "ctrl-k ctrl-s=1"));
    CHECK(lists(ui, (VividBindingQuery){.action = SAVE, .active = true, .focus = vivid_key("pane")},
        "ctrl-s=1, ctrl-k ctrl-s=1"));
    CHECK(lists(ui, (VividBindingQuery){.action = SAVE, .active = true, .scopes = "window > other"},
        "alt-shift-f5=1, ctrl-k ctrl-s=1"));
    CHECK(lists(ui, (VividBindingQuery){.keys = "ctrl-s"}, "ctrl-s=3, ctrl-s=1"));
    CHECK(lists(ui, (VividBindingQuery){.after = "ctrl-k", .active = true},
        "ctrl-k ctrl-o=2, ctrl-k ctrl-s=1"));
    CHECK(lists(ui, (VividBindingQuery){.action = MOVE_ON}, "ctrl-é=5, shift shift=5"));
    CHECK(lists(ui, (VividBindingQuery){.keys = "nonsense"}, "") &&
        lists(ui, (VividBindingQuery){.waiting = true}, "") && !vivid_waiting(ui));
    vivid_keyboard(ui, 'k', VV_CONTROL);
    CHECK(lists(ui, (VividBindingQuery){.waiting = true, .active = true},
        "ctrl-k ctrl-o=2, ctrl-k ctrl-s=1"));
    CHECK(vivid_waiting(ui) && !strcmp(vivid_waiting(ui), vivid_keys(ui, "ctrl-k")) &&
        !strcmp(s.shown, vivid_waiting(ui)) && s.waits == 1);
    vivid_keyboard(ui, 'o', VV_CONTROL);
    CHECK(s.waits == 2 && !*s.shown && !vivid_waiting(ui) && said(&s, "2"));
    VividBinding all[8];
    const size_t n = vivid_bindings(ui, (VividBindingQuery){0}, all, 8);
    CHECK(n == 8);
    for (size_t i = 0; i < n; ++i) CHECK(vivid_bind_with(ui, all[i]) && ui->hub->binding_count == 8);
    for (int key = 1; key <= VV_F24; ++key) {
        const VvStroke stroke = {(VividKeyboardKey)key, key >= VV_SHIFT_KEY &&
            key <= VV_FUNCTION_KEY ? 0 : VV_CONTROL | VV_ALT | VV_SHIFT | VV_SUPER};
        VvStroke back[VV_CHORD];
        if ((key > VV_FUNCTION_KEY && key <= ' ') || (key >= 'A' && key <= 'Z') ||
                (key >= 127 && key < VV_F1)) continue;
        CHECK(vv_parse_strokes(vv_strokes_text(ui, &stroke, 1), back) == 1 &&
            !memcmp(&stroke, back, sizeof(stroke)));
    }
    done(ui, &s);
}

static size_t follow;
static unsigned there[4];
static char *huge;
static unsigned first(Vivid *ui, const char *focus) {
    VividBinding found = {0};
    vivid_bindings(ui, (VividBindingQuery){.keys = "f5", .active = true, .focus = vivid_key(focus)}, &found,
        1);
    return found.action;
}

static void ask(Vivid *ui) {
    there[0] = first(ui, NULL);
    there[1] = first(ui, "field");
    there[2] = first(ui, "other");
    there[3] = first(ui, "window");
}

static void hint(Vivid *ui, const void *data) {
    follow = vivid_bindings(ui, (VividBindingQuery){.waiting = true, .active = true}, NULL, 0);
    ask(ui);
    if (huge) VV_NODE(ui, VV_NODE(ui, VV_ROOT, .scope = huge), .scope = "inside");
    view(ui, data);
}

static bool found(unsigned focus, unsigned field, unsigned other, unsigned window) {
    return there[0] == focus && there[1] == field && there[2] == other && there[3] == window;
}

static void views(void) {
    State s = {.takes = ~0u, .editor = vivid_editor((VividEditorOptions){0}),
        .other = vivid_editor((VividEditorOptions){0})};
    Vivid *ui = vivid_create(&(VividApp){.view = hint, .update = update}, &s);
    frame(ui);
    vivid_focus(ui, "field");
    vivid_bind(ui, "ctrl-k a", SAVE, "window > editor");
    vivid_bind(ui, "ctrl-k b", OPEN, "editor");
    vivid_bind(ui, "ctrl-k c", SHUT, "other");
    vivid_keyboard(ui, 'k', VV_CONTROL);
    CHECK(vivid_changed(ui));
    frame(ui);
    CHECK(follow == 2);
    vivid_bind(ui, "f5", SAVE, "editor");
    vivid_bind(ui, "f5", OPEN, "other");
    vivid_bind(ui, "f5", SHUT, "window");
    frame(ui);
    CHECK(found(SAVE, SAVE, OPEN, SHUT));
    ask(ui);
    CHECK(found(SAVE, SAVE, OPEN, SHUT));
    vivid_blur(ui);
    frame(ui);
    CHECK(found(SHUT, SAVE, OPEN, SHUT));
    s.gone = true;
    frame(ui);
    CHECK(found(SHUT, SAVE, OPEN, SHUT));
    frame(ui);
    CHECK(found(SHUT, SHUT, OPEN, SHUT));
    huge = malloc((size_t)2 * 1024 * 1024 + 1);
    memset(huge, 'a', (size_t)2 * 1024 * 1024);
    huge[(size_t)2 * 1024 * 1024] = 0;
    frame(ui);
    frame(ui);
    CHECK(vivid_stats(ui).overflow && ui->scopes.room <= 2 * 1024 * 1024);
    free(huge);
    huge = NULL;
    frame(ui);
    frame(ui);
    CHECK(!vivid_stats(ui).overflow && found(SHUT, SHUT, OPEN, SHUT));
    done(ui, &s);
}

static struct { const char *layout; unsigned heard; char id[32]; } system_keys;
static bool keyboard(void *data, VividKeyboardLayout *out) {
    (void)data;
    vv_layout_set(out, system_keys.layout, "A name");
    return system_keys.layout != NULL;
}

static uint32_t key_at(void *data, VividKeyboardKey us) {
    (void)data;
    return us == ';' ? 0xf6 : us == '/' ? '-' : 0;
}

static const VvHost german = {.keyboard = keyboard, .key_at = key_at};

static bool listener(void *data, VividEvent e) {
    if (e.kind == VV_KEYBOARD) {
        system_keys.heard++;
        snprintf(system_keys.id, sizeof(system_keys.id), "%s", e.text ? e.text : "none");
    }
    return update(data, e);
}

static void system_layout(void) {
    State s = {.takes = ~0u, .editor = vivid_editor((VividEditorOptions){0}),
        .other = vivid_editor((VividEditorOptions){0})};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = listener}, &s);
    VividKeyboardLayout now;
    frame(ui);
    CHECK(!vivid_keyboard_layout(ui, &now) && !now.id[0]);
    vv_adopt(ui->hub, &german, NULL);
    CHECK(!vivid_keyboard_layout(ui, &now));
    system_keys.layout = "de";
    CHECK(vivid_keyboard_layout(ui, &now) && !strcmp(now.id, "de") && !strcmp(now.name, "A name"));
    frame(ui);
    vv_keyboard_changed(ui->hub);
    CHECK(system_keys.heard == 1 && !strcmp(system_keys.id, "de") && vivid_changed(ui));
    system_keys.layout = NULL;
    vv_keyboard_changed(ui->hub);
    CHECK(system_keys.heard == 2 && !strcmp(system_keys.id, "none"));
    vivid_bind_with(ui, (VividBinding){.keys = "ctrl-;", .action = SAVE, .position = true});
    vivid_bind_with(ui, (VividBinding){.keys = "ctrl-[", .action = OPEN, .position = true});
    vivid_bind(ui, "ctrl-/", SHUT, NULL);
    CHECK(strstr(vivid_shortcut(ui, SAVE), "Ö") && strstr(vivid_shortcut(ui, OPEN), "[") &&
        strstr(vivid_shortcut(ui, SHUT), "/"));
    char longest[200] = "x";
    for (int n = 0; n < 70; ++n) memcpy(longest + 1 + 2 * n, "é", 2);
    vv_layout_set(&now, longest, NULL);
    CHECK(strlen(now.id) == 127 && !strcmp(now.id, now.name));
    vv_layout_set(&now, longest + 1, "");
    CHECK(strlen(now.id) == 126 && !strcmp(now.id, now.name));
    done(ui, &s);
}

int main(void) {
    order();
    depths();
    nothing();
    layouts();
    arguments();
    queries();
    views();
    system_layout();
    return REPORT("Keymap");
}
