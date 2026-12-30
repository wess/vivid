#ifndef VIVID_KEYS_H
#define VIVID_KEYS_H

#include "check.h"

#include "../src/internal.h"

enum { NOTHING, SAVE, OPEN, SHUT, JUMP, MOVE_ON, LOSE, TWICE };
typedef struct {
    unsigned takes;
    char log[512];
    VividEditor *editor, *other;
    VividEvent last;
    bool dialog, readonly, page, gone;
    unsigned waits;
    char shown[64];
} State;

static void note(State *s, const char *text) {
    const size_t n = strlen(s->log);
    snprintf(s->log + n, sizeof(s->log) - n, "%s%s", n ? " " : "", text);
}

static bool update(void *data, VividEvent e) {
    State *s = data;
    char text[64];
    if (e.kind == VV_WAITING) {
        s->waits++;
        snprintf(s->shown, sizeof(s->shown), "%s", e.text ? e.text : "");
        return false;
    }
    if (e.kind == VV_KEY_DOWN) {
        snprintf(text, sizeof(text), "key%d%s", (int)e.keyboard, e.repeat ? "r" : "");
        note(s, text);
        return false;
    }
    if (e.kind == VV_DISMISS) { note(s, "dismiss"); s->dialog = false; return true; }
    if (e.kind == VV_ACTIVE) { note(s, e.value > 0 ? "on" : "off"); return false; }
    if (e.kind != VV_INVOKE) return false;
    s->last = e;
    snprintf(text, sizeof(text), "%u", e.action);
    note(s, text);
    if (e.action == JUMP) vivid_focus(e.ui, "other");
    if (e.action == LOSE) s->gone = true;
    return s->takes >> e.action & 1;
}

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    const VividId window = VV_NODE(ui, VV_ROOT, .key = "window", .scope = "window");
    if (s->page) {
        VV_NODE(ui, window, .key = "list", .scope = "list", .focusable = true, .width = 100, .height = 20);
        return;
    }
    const VividId pane = VV_NODE(ui, window, .key = "pane", .scope = s->readonly ? "pane readonly" : "pane");
    if (!s->gone)
        VV_NODE(ui, pane, .key = "field", .scope = "editor", .role = VV_TEXTBOX, .editor = s->editor,
            .width = 100, .height = 20);
    VV_NODE(ui, window, .key = "other", .scope = "other", .role = VV_TEXTBOX, .editor = s->other,
        .width = 100, .height = 20);
    if (!s->dialog) return;
    const VividId box = VV_NODE(ui, window, .key = "dialog", .layer = 1, .trap = true, .action = 99,
        .role = VV_DIALOG, .scope = "dialog", .width = 90, .height = 50);
    VV_NODE(ui, box, .key = "ok", .role = VV_BUTTON, .action = 50, .width = 50, .height = 20);
}

static double now = 1;
static void frame(Vivid *ui) { vivid_frame(ui, 300, 200, 1, now += 0.01); }

static Vivid *made(State *s, const char *focus) {
    *s = (State){.takes = ~0u, .editor = vivid_editor((VividEditorOptions){0}),
        .other = vivid_editor((VividEditorOptions){0}), .page = focus && !strcmp(focus, "list")};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, s);
    frame(ui);
    if (focus) CHECK(vivid_focus(ui, focus));
    return ui;
}

static inline void done(Vivid *ui, State *s) {
    vivid_destroy(ui);
    vivid_editor_free(s->editor);
    vivid_editor_free(s->other);
}

static bool type(Vivid *ui, const char *text, bool repeat) {
    const bool used = vivid_keystroke(ui, (VividKeystroke){.key = vv_character((unsigned char)*text),
        .text = text, .repeat = repeat, .modifiers = *text >= 'A' && *text <= 'Z' ? VV_SHIFT : 0});
    return used || vivid_text(ui, text);
}

static void types(Vivid *ui, const char *text) { for (; *text; ++text) type(ui, (char[]){*text, 0}, false); }

static bool said(State *s, const char *want) {
    const bool same = !strcmp(s->log, want);
    if (!same) fprintf(stderr, "said \"%s\", not \"%s\"\n", s->log, want);
    s->log[0] = 0;
    return same;
}

static bool holds(const State *s, const char *want) {
    const char *text = vivid_editor_text(s->editor);
    if (strcmp(text, want)) fprintf(stderr, "holds \"%s\", not \"%s\"\n", text, want);
    return !strcmp(text, want);
}

#endif
