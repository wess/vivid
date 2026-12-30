#include "keys.h"

static void replays(void) {
    State s;
    Vivid *ui = made(&s, "field");
    vivid_bind(ui, "j k", SAVE, "editor");
    types(ui, "ajx");
    CHECK(holds(&s, "ajx") && said(&s, ""));
    types(ui, "jk");
    CHECK(holds(&s, "ajx") && said(&s, "1"));
    types(ui, "jjk");
    CHECK(holds(&s, "ajxj") && said(&s, "1"));
    types(ui, "jJ");
    CHECK(holds(&s, "ajxjjJ"));
    types(ui, "j");
    CHECK(holds(&s, "ajxjjJ") && isfinite(vivid_deadline(ui)));
    vivid_poll(ui, now += 0.5);
    CHECK(holds(&s, "ajxjjJ"));
    vivid_poll(ui, now += 0.6);
    CHECK(holds(&s, "ajxjjJj") && !isfinite(vivid_deadline(ui)));
    types(ui, "j");
    ui->time = now += 2;
    types(ui, "k");
    CHECK(holds(&s, "ajxjjJjjk") && said(&s, ""));
    types(ui, "j");
    vivid_text(ui, "+");
    CHECK(holds(&s, "ajxjjJjjkj+"));
    types(ui, "j");
    CHECK(vivid_compose(ui, "ni", 2, 2) && !strcmp(vivid_editor_text(s.editor), "ajxjjJjjkj+jni"));
    vivid_compose(ui, "", 0, 0);
    types(ui, "j");
    vivid_keyboard(ui, VV_BACKSPACE, 0);
    CHECK(holds(&s, "ajxjjJjjkj+j"));
    vivid_editor_set(s.editor, "");
    vivid_bind(ui, "g", OPEN, "editor");
    vivid_bind(ui, "g h i", SHUT, "editor");
    types(ui, "ghx");
    CHECK(holds(&s, "hx") && said(&s, "2"));
    types(ui, "ghjk");
    CHECK(holds(&s, "hxh") && said(&s, "2 1"));
    types(ui, "ghghi");
    CHECK(holds(&s, "hxhh") && said(&s, "2 3"));
    s.takes = 0;
    types(ui, "jk");
    CHECK(holds(&s, "hxhhjk") && said(&s, "1"));
    types(ui, "ghi");
    CHECK(holds(&s, "hxhhjkghi") && said(&s, "3 2"));
    done(ui, &s);
}

static void interrupted(void) {
    State s;
    Vivid *ui = made(&s, "field");
    vivid_bind(ui, "j k", SAVE, "editor");
    vivid_bind(ui, "cmd-k cmd-s", OPEN, NULL);
    vivid_bind(ui, "cmd-k", SHUT, NULL);
    types(ui, "j");
    CHECK(vivid_focus(ui, "other"));
    CHECK(holds(&s, "j") && !vivid_editor_length(s.other) && !ui->waiting.count);
    types(ui, "k");
    CHECK(!strcmp(vivid_editor_text(s.other), "k") && said(&s, ""));
    vivid_focus(ui, "field");
    const VividRect here = rect_of(ui, "field"), there = rect_of(ui, "other");
    vivid_editor_set(s.editor, "");
    types(ui, "j");
    vivid_pointer(ui, here.x + 5, here.y + 5, 1);
    CHECK(holds(&s, "j"));
    vivid_pointer(ui, here.x + 5, here.y + 5, 0);
    types(ui, "j");
    vivid_pointer(ui, there.x + 5, there.y + 5, 1);
    vivid_pointer(ui, there.x + 5, there.y + 5, 0);
    CHECK(vivid_editor_length(s.editor) == 2 && !strcmp(vivid_editor_text(s.other), "k") &&
        vivid_focused(ui, "other"));
    s.log[0] = 0;
    vivid_keyboard(ui, 'k', VV_COMMAND);
    vivid_pointer(ui, here.x + 5, here.y + 5, 1);
    CHECK(said(&s, "3"));
    vivid_pointer(ui, here.x + 5, here.y + 5, 0);
    vv_activate(ui, true);
    vivid_editor_set(s.editor, "");
    s.log[0] = 0;
    types(ui, "j");
    vv_activate(ui, false);
    CHECK(holds(&s, "j") && said(&s, "off") && !ui->waiting.count);
    vv_activate(ui, true);
    types(ui, "k");
    CHECK(holds(&s, "jk") && said(&s, "on"));
    vivid_editor_set(s.editor, "");
    vivid_editor_set(s.other, "");
    vivid_bind(ui, "g", JUMP, "editor");
    vivid_bind(ui, "g h i", SAVE, "editor");
    types(ui, "ghx");
    CHECK(said(&s, "4") && holds(&s, "") && !strcmp(vivid_editor_text(s.other), "hx") &&
        vivid_focused(ui, "other"));
    vivid_focus(ui, "field");
    types(ui, "j");
    s.gone = true;
    s.waits = 0;
    frame(ui);
    CHECK(!ui->waiting.count && !strcmp(vivid_editor_text(s.other), "hx") && s.waits == 1 && !*s.shown);
    done(ui, &s);
}

static void held(void) {
    State s;
    Vivid *ui = made(&s, "field");
    vivid_bind(ui, "cmd-k cmd-s", OPEN, NULL);
    vivid_bind(ui, "cmd-k", SHUT, NULL);
    vivid_bind(ui, "cmd-s", SAVE, NULL);
    const VividKeystroke k = {.key = 'k', .modifiers = VV_COMMAND, .repeat = true};
    vivid_keyboard(ui, 'k', VV_COMMAND);
    for (int i = 0; i < 5; ++i) CHECK(vivid_keystroke(ui, k));
    CHECK(said(&s, "") && ui->waiting.count == 1);
    vivid_keyboard(ui, 's', VV_COMMAND);
    CHECK(said(&s, "2"));
    vivid_bind(ui, "j k", SAVE, "editor");
    type(ui, "j", false);
    for (int i = 0; i < 4; ++i) type(ui, "j", true);
    vivid_poll(ui, now += 2);
    CHECK(holds(&s, "jjjjj"));
    vivid_keystroke(ui, (VividKeystroke){.key = 's', .modifiers = VV_COMMAND, .repeat = true});
    CHECK(said(&s, "1"));
    vivid_keystroke(ui, (VividKeystroke){.key = 'u', .modifiers = VV_COMMAND, .repeat = true});
    CHECK(said(&s, "key117r"));
    done(ui, &s);
}

static void methods(void) {
    State s;
    Vivid *ui = made(&s, "field");
    vivid_bind(ui, "j k", SAVE, "editor || list");
    CHECK(!vivid_keystroke(ui, (VividKeystroke){.key = 'j', .text = ""}) && !ui->waiting.count);
    CHECK(!vivid_keystroke(ui, (VividKeystroke){.key = 'j',
        .text = "far too long for a key, and nobody has seen one"}) && !ui->waiting.count);
    s.page = true;
    frame(ui);
    CHECK(vivid_focus(ui, "list"));
    CHECK(vivid_keystroke(ui, (VividKeystroke){.key = 'j', .text = ""}) && ui->waiting.count == 1);
    vivid_keystroke(ui, (VividKeystroke){.key = 'k', .text = ""});
    CHECK(said(&s, "1"));
    done(ui, &s);
}

static void menus(void) {
    State s;
    Vivid *ui = made(&s, "field");
    vivid_bind(ui, "j k", SAVE, "editor");
    vivid_bind(ui, "ctrl-a", OPEN, NULL);
    vivid_bind(ui, "ctrl-a b", SHUT, NULL);
    vivid_bind(ui, "j ctrl-a", TWICE, NULL);
    CHECK(vivid_keyboard(ui, 'a', VV_CONTROL) && vivid_waiting(ui) && said(&s, ""));
    CHECK(vv_menu_key(ui, 'a', VV_CONTROL) && !vivid_waiting(ui) && said(&s, "2 2"));
    types(ui, "j");
    CHECK(vv_menu_key(ui, 'a', VV_CONTROL) && holds(&s, "j") && said(&s, "2"));
    done(ui, &s);
}

static void escapes(void) {
    State s;
    Vivid *ui = made(&s, "field");
    s.dialog = true;
    frame(ui);
    CHECK(vivid_focused(ui, "ok"));
    vivid_bind(ui, "escape", SHUT, "window");
    s.takes = 0;
    CHECK(vivid_keyboard(ui, VV_ESCAPE, 0) && said(&s, "3 dismiss"));
    frame(ui);
    CHECK(vivid_focused(ui, "field"));
    s.dialog = true;
    s.takes = ~0u;
    frame(ui);
    CHECK(vivid_keyboard(ui, VV_ESCAPE, 0) && said(&s, "3") && s.dialog);
    vivid_bind(ui, "escape", VV_NO_ACTION, "dialog");
    CHECK(vivid_keyboard(ui, VV_ESCAPE, 0) && said(&s, "dismiss") && !s.dialog);
    vivid_unbind_all(ui);
    vivid_bind(ui, "escape q", SAVE, NULL);
    s.dialog = true;
    frame(ui);
    CHECK(vivid_keyboard(ui, VV_ESCAPE, 0) && said(&s, "") && s.dialog);
    vivid_poll(ui, now += 2);
    CHECK(said(&s, "dismiss") && !s.dialog);
    s.dialog = true;
    frame(ui);
    vivid_bind(ui, "enter q", SAVE, NULL);
    CHECK(vivid_keyboard(ui, VV_ENTER, 0) && !strcmp(s.log, ""));
    done(ui, &s);
}

static void tap(Vivid *ui, unsigned bit) { vivid_modifiers(ui, bit); vivid_modifiers(ui, 0); }

static void modifiers(void) {
    State s;
    Vivid *ui = made(&s, "field");
    CHECK(vivid_bind(ui, "shift shift", SAVE, NULL) && vivid_bind(ui, "alt", OPEN, NULL) &&
        !vivid_bind(ui, "ctrl-shift", SHUT, NULL));
    tap(ui, VV_SHIFT);
    CHECK(said(&s, "") && ui->waiting.count == 1);
    tap(ui, VV_SHIFT);
    CHECK(said(&s, "1") && !ui->waiting.count);
    tap(ui, VV_ALT);
    CHECK(said(&s, "2"));
    vivid_modifiers(ui, VV_CAPS);
    vivid_modifiers(ui, VV_CAPS | VV_ALT);
    vivid_modifiers(ui, VV_CAPS);
    CHECK(said(&s, "2"));
    vivid_modifiers(ui, 0);
    vivid_modifiers(ui, VV_SHIFT);
    types(ui, "AB");
    vivid_modifiers(ui, 0);
    CHECK(!ui->waiting.count && holds(&s, "AB"));
    vivid_modifiers(ui, VV_ALT);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = 5, .y = 5,
        .button = VV_PRIMARY, .modifiers = VV_ALT});
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_UP, .x = 5, .y = 5,
        .button = VV_PRIMARY, .modifiers = VV_ALT});
    vivid_modifiers(ui, 0);
    vivid_modifiers(ui, VV_ALT);
    vivid_scroll(ui, 5, 5, 0, 5, VV_ALT);
    vivid_modifiers(ui, 0);
    vivid_modifiers(ui, VV_ALT);
    vivid_modifiers(ui, VV_ALT | VV_SHIFT);
    vivid_modifiers(ui, VV_ALT);
    vivid_modifiers(ui, 0);
    vv_activate(ui, true);
    vivid_modifiers(ui, VV_ALT);
    vv_activate(ui, false);
    CHECK(said(&s, "on off"));
    vivid_editor_set(s.editor, "");
    tap(ui, VV_SHIFT);
    types(ui, "c");
    CHECK(holds(&s, "c") && said(&s, ""));
    vivid_bind(ui, "ctrl-k ctrl-s", SHUT, NULL);
    vivid_keyboard(ui, 'k', VV_CONTROL);
    tap(ui, VV_CONTROL);
    CHECK(ui->waiting.count == 1);
    vivid_keyboard(ui, 's', VV_CONTROL);
    CHECK(said(&s, "3"));
    vivid_unbind_all(ui);
    tap(ui, VV_SHIFT);
    CHECK(!ui->waiting.count);
    done(ui, &s);
}

static unsigned seed = 5;
static unsigned next(unsigned n) { seed = seed * 1103515245 + 12345; return (seed >> 16) % n; }

static void noise(void) {
    State s;
    Vivid *ui = made(&s, "field");
    static const char *const keys[] = {"j k", "j", "a b c", "a b", "shift shift", "b",
        "c a", "ctrl-k a", "é a"};
    char want[4096] = "";
    s.takes = 0;
    for (unsigned i = 0; i < 20000; ++i) {
        const unsigned what = next(40);
        if (what < 24) {
            const char c[2] = {"jkabcxyz"[next(8)], 0};
            strcat(want, c);
            type(ui, c, next(4) == 0);
        } else if (what == 24) vivid_poll(ui, now += 0.3 * next(6));
        else if (what == 25) frame(ui);
        else if (what == 26) vivid_bind(ui, keys[next(9)], 1 + next(3), next(2) ? "editor" : NULL);
        else if (what == 27) vivid_bind(ui, keys[next(9)], next(2) ? VV_NO_ACTION : MOVE_ON, "window");
        else if (what == 28) vivid_unbind(ui, 1 + next(5));
        else if (what == 29) tap(ui, 1u << next(4));
        else if (what == 30) { strcat(want, "+"); vivid_text(ui, "+"); }
        else if (what == 31) vv_activate(ui, next(2));
        else if (what == 32) vivid_keyboard(ui, 'k', VV_CONTROL);
        else if (what == 33) {
            strcat(want, "é");
            if (!vivid_keystroke(ui, (VividKeystroke){.base = 0xe9, .text = "é"})) vivid_text(ui, "é");
        }
        else if (what == 34 && next(8) == 0) vivid_unbind_all(ui);
        if (strlen(want) > 4000) {
            vivid_poll(ui, now += 2);
            CHECK(!strcmp(vivid_editor_text(s.editor), want));
            vivid_editor_set(s.editor, "");
            want[0] = 0;
        }
    }
    done(ui, &s);
}

int main(void) {
    replays();
    interrupted();
    held();
    methods();
    menus();
    escapes();
    modifiers();
    noise();
    return REPORT("Chords");
}
