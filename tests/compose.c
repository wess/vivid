#include "check.h"

#include "../src/internal.h"

typedef struct {
    char text[256], marked[256];
    size_t at, start, end;
    unsigned composes, texts, frames;
    bool secret, refuse, gone, paragraph;
    VividEvent last;
} State;

static bool field(Vivid *ui, const VividEvent *e, void *context) {
    State *s = context;
    (void)ui;
    if (e->kind == VV_COMPOSE) {
        s->composes++;
        if (s->refuse) return false;
        snprintf(s->marked, sizeof(s->marked), "%s", e->text);
        s->start = e->start;
        s->end = e->end;
        return true;
    }
    if (e->kind != VV_TEXT_INPUT) return false;
    char rest[256];
    size_t from = s->at;
    s->texts++;
    s->last = *e;
    snprintf(rest, sizeof(rest), "%s", s->text + (e->replace ? e->end : s->at));
    if (e->replace) from = e->start;
    s->marked[0] = 0;
    snprintf(s->text + from, sizeof(s->text) - from, "%s%s", e->text, rest);
    s->at = from + strlen(e->text);
    return true;
}

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    const VividInput in = {.text = s->text, .start = s->at, .end = s->at,
        .caret = {10, 2, 1, 16}, .secret = s->secret};
    if (!s->gone)
        VV_NODE(ui, VV_ROOT, .key = "field", .role = VV_CANVAS, .focusable = true, .input = &in,
            .handler = field, .context = (void *)s, .absolute = true, .x = 20, .y = 30,
            .width = 200, .height = 20);
    VV_NODE(ui, VV_ROOT, .key = "plain", .focusable = true, .handler = field, .context = (void *)s,
        .absolute = true, .y = 100, .width = 200, .height = 20);
}

static double now = 1;
static void frame(Vivid *ui) { vivid_frame(ui, 300, 200, 1, now += 0.01); }

static struct { bool active; VividRect caret; } moved;
static void input_moved(void *host, Vivid *ui, bool active, VividRect caret) {
    (void)host; (void)ui;
    moved.active = active;
    moved.caret = caret;
}

static const VvHost host = {.input_moved = input_moved};

static void commits(void) {
    State s = {.text = "ab", .at = 1};
    Vivid *ui = vivid_create(&(VividApp){.view = view}, &s);
    vv_adopt(ui->hub, &host, NULL);
    frame(ui);
    CHECK(!vivid_compose(ui, "x", 1, 1));
    vivid_focus(ui, "field");
    frame(ui);
    CHECK(moved.active && moved.caret.x == 30 && moved.caret.y == 32 && moved.caret.h == 16);
    CHECK(vivid_compose(ui, "にほ", 3, 6) && !strcmp(s.marked, "にほ") && s.start == 3 && s.end == 6 &&
        !strcmp(s.text, "ab"));
    VvTextTarget t;
    CHECK(vv_text_target(ui, &t) && t.marking && t.selection.head == 1 && !strcmp(t.text, "ab") &&
        !strcmp(vv_marked(ui), "にほ"));
    CHECK(vivid_compose(ui, "にほ", 1, SIZE_MAX) && s.start == 0 && s.end == 6);
    CHECK(vivid_compose(ui, "にほ", 5, 2) && s.start == 0 && s.end == 3);
    CHECK(vivid_text(ui, "日本") && !strcmp(s.text, "a日本b") && !*s.marked);
    CHECK(vv_text_target(ui, &t) && !t.marking && !vv_marked(ui));
    vivid_compose(ui, "x", 1, 1);
    CHECK(vivid_compose(ui, "", 0, 0) && !*s.marked && !strcmp(s.text, "a日本b"));
    const unsigned before = s.composes;
    CHECK(vivid_compose(ui, NULL, 0, 0) && s.composes == before);
    frame(ui);
    CHECK(vv_text_replace(ui, "ä", 0, 1) && s.last.replace && !strcmp(s.text, "ä日本b"));
    frame(ui);
    CHECK(!vv_text_replace(ui, "", 2, 2) && vv_text_replace(ui, "", 2, 5) && !strcmp(s.text, "ä本b"));
    frame(ui);
    CHECK(vv_text_replace(ui, "é", SIZE_MAX, 1) && s.last.start == 0 && s.last.end == 0 &&
        !strcmp(s.text, "éä本b"));
    CHECK(vv_text_erase(ui, 1, 0) && s.last.replace && s.last.start == 0 && s.last.end == 2 &&
        !strcmp(s.text, "ä本b"));
    CHECK(vv_text_erase(ui, SIZE_MAX, SIZE_MAX) && !strcmp(s.text, ""));
    vivid_text(ui, "!");
    CHECK(!s.last.replace);
    vivid_focus(ui, "plain");
    frame(ui);
    CHECK(!moved.active && !vivid_compose(ui, "x", 1, 1));
    vivid_destroy(ui);
}

static void settles(void) {
    State s = {.text = ""};
    Vivid *ui = vivid_create(&(VividApp){.view = view}, &s);
    frame(ui);
    vivid_focus(ui, "field");
    vivid_compose(ui, "ni", 2, 2);
    vivid_pointer(ui, 30, 40, 1);
    CHECK(!strcmp(s.text, "ni") && !*s.marked && !vv_marked(ui));
    vivid_pointer(ui, 30, 40, 0);
    vivid_compose(ui, "hao", 3, 3);
    vivid_focus(ui, "plain");
    CHECK(!strcmp(s.text, "nihao") && !*s.marked && !ui->marked.text);
    vivid_focus(ui, "field");
    vivid_compose(ui, "x", 1, 1);
    s.gone = true;
    frame(ui);
    CHECK(!ui->marked.text && !strcmp(s.text, "nihao"));
    s.gone = false;
    frame(ui);
    vivid_focus(ui, "field");
    s.refuse = true;
    CHECK(!vivid_compose(ui, "x", 1, 1) && !ui->marked.text);
    s.refuse = false;
    s.secret = true;
    frame(ui);
    CHECK(!vivid_compose(ui, "x", 1, 1) && vivid_text(ui, "x"));
    s.secret = false;
    frame(ui);
    char *big = malloc(100001);
    memset(big, 'a', 100000);
    big[100000] = 0;
    CHECK(!vivid_compose(ui, big, 0, 0));
    free(big);
    vivid_compose(ui, "left over", 0, 0);
    vivid_destroy(ui);
}

static void shortcuts(void) {
    State s = {.text = ""};
    Vivid *ui = vivid_create(&(VividApp){.view = view}, &s);
    frame(ui);
    vivid_focus(ui, "field");
    vivid_bind(ui, "j", 1, NULL);
    vivid_bind(ui, "j k", 2, "nowhere || !nowhere");
    CHECK(vivid_keystroke(ui, (VividKeystroke){.key = 'j', .text = "j"}));
    CHECK(!vivid_keystroke(ui, (VividKeystroke){.key = 'x', .text = "x"}) && vivid_text(ui, "x") &&
        !strcmp(s.text, "jx"));
    vivid_destroy(ui);
}

static bool jumps(void *data, VividEvent e) {
    (void)data;
    if (e.kind == VV_INVOKE && e.action == 1) vivid_focus(e.ui, "plain");
    return e.kind == VV_INVOKE;
}

static void replaces(void) {
    State s = {.text = "e", .at = 1};
    const VividKeystroke j = {.key = 'j', .text = "j"};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = jumps}, &s);
    frame(ui);
    vivid_focus(ui, "field");
    vivid_bind(ui, "j k", 2, "!nowhere");
    CHECK(vivid_keystroke(ui, j) && vivid_waiting(ui) && vv_text_replace(ui, "é", 0, 1));
    CHECK(!vivid_waiting(ui) && !strcmp(s.text, "éj") && s.last.start == 0 && s.last.end == 1);
    frame(ui);
    s.at = 3;
    frame(ui);
    CHECK(vivid_keystroke(ui, j) && vv_text_replace(ui, "x", 3, 4) && !strcmp(s.text, "éjx"));
    frame(ui);
    vivid_bind(ui, "j", 1, "!nowhere");
    CHECK(vivid_keystroke(ui, j) && !vv_text_replace(ui, "é", 0, 2) && vivid_focused(ui, "plain") &&
        !strcmp(s.text, "éjx"));
    vivid_focus(ui, "field");
    CHECK(vivid_keystroke(ui, j) && !vv_text_erase(ui, 1, 0) && !strcmp(s.text, "éjx"));
    vivid_destroy(ui);
}

static VividEditor *shown;
static void editing(Vivid *ui, const void *data) {
    (void)data;
    if (shown)
        VV_NODE(ui, VV_ROOT, .key = "editor", .role = VV_TEXTBOX, .editor = shown,
            .width = 100, .height = 20);
}

static void freed(void) {
    VvTextTarget t;
    VividRect caret;
    shown = vivid_editor((VividEditorOptions){0});
    Vivid *ui = vivid_create(&(VividApp){.view = editing}, NULL);
    frame(ui);
    vivid_focus(ui, "editor");
    CHECK(vivid_compose(ui, "ni", 2, 2) && vv_text_target(ui, &t) && t.marking &&
        !strcmp(vv_marked(ui), "ni") && vv_text_spot(ui, &caret));
    vivid_editor_free(shown);
    shown = NULL;
    CHECK(!vv_text_target(ui, &t) && !t.text && !vv_marked(ui) && !vv_text_spot(ui, &caret) &&
        !vivid_compose(ui, "x", 1, 1));
    vivid_destroy(ui);
}

static void erases(void) {
    shown = vivid_editor((VividEditorOptions){0});
    Vivid *ui = vivid_create(&(VividApp){.view = editing}, NULL);
    frame(ui);
    vivid_focus(ui, "editor");
    vivid_bind(ui, "backspace", 1, NULL);
    vivid_bind(ui, "j k", 2, "!nowhere");
    vivid_text(ui, "aéb日c");
    CHECK(vv_text_erase(ui, 4, 0) && !strcmp(vivid_editor_text(shown), "aéb"));
    CHECK(vv_text_erase(ui, 2, 0) && !strcmp(vivid_editor_text(shown), "a"));
    CHECK(!vv_text_erase(ui, 0, 0) && !vv_text_erase(ui, 0, 5));
    CHECK(vivid_editor_undo(shown) && !strcmp(vivid_editor_text(shown), "aéb"));
    vivid_editor_select(shown, 4, 4);
    CHECK(vivid_keystroke(ui, (VividKeystroke){.key = 'j', .text = "j"}) && vivid_waiting(ui));
    CHECK(vv_text_erase(ui, 1, 0) && !vivid_waiting(ui) && !strcmp(vivid_editor_text(shown), "aéb"));
    CHECK(vv_text_erase(ui, SIZE_MAX, SIZE_MAX) && !vivid_editor_length(shown));
    vivid_text(ui, "e");
    CHECK(vivid_keystroke(ui, (VividKeystroke){.key = 'j', .text = "j"}) && vv_text_replace(ui, "é", 0, 1) &&
        !strcmp(vivid_editor_text(shown), "éj"));
    vivid_destroy(ui);
    vivid_editor_free(shown);
    shown = NULL;
}

int main(void) {
    commits();
    settles();
    shortcuts();
    replaces();
    freed();
    erases();
    return REPORT("Composing");
}
