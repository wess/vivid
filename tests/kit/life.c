#include "../check.h"
#include "../../src/editor/editor.h"
#include <vivid/kit.h>

enum { NODE, FIELD, CODE, MARKDOWN, KINDS };
typedef struct { VividEditor *editor; unsigned kind; VividEventKind on; bool dialog, secret;
    unsigned freed; } State;

static bool update(void *data, VividEvent e) {
    State *s = data;
    if (e.kind != s->on || !s->editor || (e.kind == VV_FOCUS && e.value > 0)) return false;
    vivid_editor_free(s->editor);
    s->editor = NULL;
    s->freed++;
    CHECK(!e.text || strlen(e.text) < 100);
    return true;
}

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    if (s->editor && s->kind == NODE)
        VV_NODE(ui, VV_ROOT, .id = 5, .role = VV_TEXTBOX, .editor = s->editor, .action = 1,
            .listen = VV_LISTEN(VV_FOCUS), .width = 200, .height = 30, .ink = VV_COLOR(0xffffff));
    if (s->editor && s->kind == FIELD)
        vivid_textinput(ui, VV_ROOT, (VividTextInput){.editor = s->editor, .label = "Name",
            .id = 5, .action = 1});
    if (s->editor && s->kind == CODE)
        vivid_codeeditor(ui, VV_ROOT, (VividCodeEditor){.editor = s->editor, .label = "Code", .id = 5,
            .action = 1, .height = 100});
    if (s->editor && s->kind == MARKDOWN)
        vivid_markdowneditor(ui, VV_ROOT, (VividMarkdownEditor){.editor = s->editor, .label = "Text", .id = 5,
            .action = 1, .height = 100});
    if (!s->dialog) return;
    const VividId d = VV_NODE(ui, VV_ROOT, .key = "dialog", .role = VV_DIALOG, .layer = 1, .trap = true,
        .anchor = VV_CENTERED);
    VV_NODE(ui, d, .key = "ok", .role = VV_BUTTON, .action = 2, .text = "OK", .ink = VV_COLOR(0xffffff));
}

static double now;
static void frame(Vivid *ui) { CHECK(vivid_frame(ui, 300, 300, 1, now += 0.1)); }

static void once(unsigned kind, VividEventKind on, bool secret) {
    State s = {vivid_editor((VividEditorOptions){.secret = secret}), kind, on, false, secret, 0};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, &s);
    frame(ui);
    CHECK(vivid_focus_key(ui, 5));
    if (on != VV_CHANGE) { vivid_text(ui, "new"); frame(ui); }
    if (on == VV_CHANGE) vivid_text(ui, "n");
    else if (on == VV_SUBMIT) vivid_keyboard(ui, VV_ENTER, kind == CODE || kind == MARKDOWN ? VV_COMMAND : 0);
    else { s.dialog = true; frame(ui); }
    CHECK(s.freed == 1);
    CHECK(!vv_editor_focused(ui) && !vv_editor_secret(vv_editor_focused(ui)));
    vivid_text(ui, "more");
    vivid_compose(ui, "x", 0, 1);
    vivid_keyboard(ui, VV_BACKSPACE, 0);
    vivid_keyboard(ui, 'a', VV_COMMAND);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = 20, .y = 20, .button = VV_PRIMARY});
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_MOVE, .x = 60, .y = 20});
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_UP, .x = 60, .y = 20, .button = VV_PRIMARY});
    frame(ui);
    CHECK(!ui->editor_count && s.freed == 1);
    vivid_destroy(ui);
}

static void closing(void) {
    State s = {vivid_editor((VividEditorOptions){0}), FIELD, VV_EVENT_KINDS, false, false, 0};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, &s);
    frame(ui);
    frame(ui);
    CHECK(ui->editor_count == 1 && ui->editors[0]->holders == 1);
    vivid_editor_free(s.editor);
    vivid_destroy(ui);
}

static VividEditor *cleaned;
static size_t seen;
static bool clean(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui; (void)context;
    if (e->kind != VV_CHANGE && e->kind != VV_SUBMIT) return false;
    static char much[100001];
    memset(much, 'A', sizeof(much) - 1);
    vivid_editor_set(cleaned, much);
    return false;
}

static bool hear(void *data, VividEvent e) {
    (void)data;
    if (e.kind == VV_CHANGE || e.kind == VV_SUBMIT) seen = strlen(e.text);
    return false;
}

static void dirty(Vivid *ui, const void *data) {
    switch (*(const unsigned *)data) {
        case NODE:
            VV_NODE(ui, VV_ROOT, .id = 5, .role = VV_TEXTBOX, .editor = cleaned, .action = 1,
                .handler = clean, .width = 200, .height = 30);
        break;
        case FIELD:
            vivid_textinput(ui, VV_ROOT, (VividTextInput){.editor = cleaned, .label = "Name", .id = 5,
                .action = 1, .on = clean});
        break;
        case CODE:
            vivid_codeeditor(ui, VV_ROOT, (VividCodeEditor){.editor = cleaned, .label = "Code", .id = 5,
                .action = 1, .on = clean, .height = 100});
        break;
        default:
            vivid_markdowneditor(ui, VV_ROOT, (VividMarkdownEditor){.editor = cleaned, .label = "Text",
                .id = 5, .action = 1, .on = clean, .height = 100});
        break;
    }
}

static void stale(unsigned kind) {
    cleaned = vivid_editor((VividEditorOptions){0});
    Vivid *ui = vivid_create(&(VividApp){.view = dirty, .update = hear}, &kind);
    frame(ui);
    vivid_focus_key(ui, 5);
    seen = 0;
    vivid_text(ui, "new");
    CHECK(seen == 100000);
    frame(ui);
    seen = 0;
    vivid_keyboard(ui, VV_ENTER, kind == CODE || kind == MARKDOWN ? VV_COMMAND : 0);
    CHECK(seen == 100000);
    vivid_destroy(ui);
    vivid_editor_free(cleaned);
}

static bool chatty(void *data, VividEvent e) {
    (void)data;
    if (e.kind == VV_TIMER) memset(vivid_copy(e.ui, (char[1024]){0}, 1024), 1, 1024);
    return false;
}

static void much(unsigned kind) {
    char text[4001];
    for (size_t i = 0; i < sizeof(text) - 1; ++i) text[i] = "Some words *here* and [a link](x). "[i % 35];
    text[sizeof(text) - 1] = 0;
    State s = {vivid_editor((VividEditorOptions){.multiline = true}), kind, VV_EVENT_KINDS, false, false, 0};
    vivid_editor_set(s.editor, text);
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = chatty}, &s);
    for (unsigned i = 0; i < 4; ++i) frame(ui);
    size_t before = 0;
    for (unsigned i = 0; i < 3000; ++i) {
        vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_MOVE, .x = 100 + (float)(i % 90),
            .y = 50 + (float)(i % 7)});
        if (i == 20) before = ui->arena.held;
    }
    CHECK(ui->arena.held <= before + 65536);
    vivid_timer(ui, 1, 0.01, true);
    for (unsigned i = 0; i < 30000; ++i) vivid_poll(ui, now += 0.02);
    CHECK(ui->arena.held < before + (16u << 20));
    vivid_destroy(ui);
    vivid_editor_free(s.editor);
}

static void wide(void) {
    enum { BYTES = 2000000 };
    char *text = malloc(BYTES + 1);
    for (size_t i = 0; i < BYTES; ++i) text[i] = i % 2 ? 'a' : '|';
    text[BYTES] = 0;
    State s = {vivid_editor((VividEditorOptions){.multiline = true}), MARKDOWN,
        VV_EVENT_KINDS, false, false, 0};
    vivid_editor_set(s.editor, text);
    Vivid *ui = vivid_create(&(VividApp){.view = view}, &s);
    for (unsigned i = 0; i < 3; ++i) frame(ui);
    CHECK(ui->arena.held < 32u << 20);
    vivid_destroy(ui);
    vivid_editor_free(s.editor);
    free(text);
}

int main(void) {
    wide();
    much(CODE);
    much(MARKDOWN);
    for (unsigned kind = 0; kind < KINDS; ++kind) {
        once(kind, VV_CHANGE, false);
        once(kind, VV_SUBMIT, false);
        once(kind, VV_FOCUS, false);
        stale(kind);
    }
    once(NODE, VV_SUBMIT, true);
    once(FIELD, VV_CHANGE, true);
    closing();
    return REPORT("Life");
}
