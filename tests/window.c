#include "check.h"

#include <vivid/kit.h>
#include "../src/internal.h"
#include "../src/editor/editor.h"

typedef struct { unsigned rows, frames, refused, asked, ups; bool resize, close, keep; char seen[64];
    VividEditor *editor; } State;
static double now;

static bool window_frame(void *data, Vivid *ui, const VividRect *to, bool move, bool resize) {
    State *s = data;
    (void)move;
    if (resize) *(vivid_frame(ui, to->w, to->h, 1, now += 0.1) ? &s->frames : &s->refused) += 1;
    return true;
}

static bool window(void *data, Vivid *ui, VividCommand command) {
    (void)data;
    if (command == VV_WINDOW_CLOSE && vv_close_window(ui)) ui->shown.hidden = true;
    return ui->shown.hidden;
}

static const VvHost host = {.window_frame = window_frame, .window = window};

static bool update(void *data, VividEvent e) {
    State *s = data;
    if (e.kind == VV_CLOSE) {
        s->asked++;
        if (s->close && s->asked < 100) vivid_window(e.ui, VV_WINDOW_CLOSE);
        if (s->keep) vivid_keep_open(e.ui);
    }
    if (e.kind == VV_POINTER_UP) s->ups++;
    if ((e.kind == VV_POINTER_UP || e.kind == VV_SUBMIT) && s->resize) {
        s->rows = 0;
        if (s->editor) vivid_editor_set(s->editor, "");
        vivid_window_resize(e.ui, 320, 200);
        if (e.text) snprintf(s->seen, sizeof(s->seen), "%s", e.text);
        return true;
    }
    return false;
}

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    for (unsigned i = 0; i < s->rows; ++i)
        Label(vivid_format(ui, "Row %u", i), .key = vivid_format(ui, "row%u", i));
    if (!s->rows) return;
    if (s->editor)
        VV_NODE(ui, VV_ROOT, .key = "edit", .role = VV_TEXTBOX, .editor = s->editor, .action = 1,
            .width = 200, .height = 30);
    VV_NODE(ui, VV_ROOT, .key = "box", .listen = VV_LISTEN(VV_POINTER_UP), .width = 200, .height = 30,
        .fill = VV_COLOR(0x203040));
}

static Vivid *made(State *s) {
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, s);
    vv_adopt(ui->hub, &host, s);
    CHECK(vivid_frame(ui, 300, 200, 1, now += 0.1));
    return ui;
}

static void resized(void) {
    State s = {.rows = 2, .resize = true};
    Vivid *ui = made(&s);
    VividRect r;
    CHECK(vivid_rect(ui, vivid_key("box"), &r));
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = r.x + 5, .y = r.y + 5,
        .button = VV_PRIMARY, .clicks = 1});
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_UP, .x = r.x + 5, .y = r.y + 5,
        .button = VV_PRIMARY, .clicks = 1});
    CHECK(s.ups == 1 && s.refused == 1 && !s.frames && vivid_changed(ui));
    CHECK(vivid_window_resize(ui, 320, 200) && s.frames == 1);
    vivid_destroy(ui);

    s = (State){.rows = 2, .resize = true, .editor = vivid_editor((VividEditorOptions){0})};
    ui = made(&s);
    CHECK(vivid_focus(ui, "edit") && vivid_text(ui, "hello"));
    CHECK(vivid_keyboard(ui, VV_ENTER, 0) && s.refused == 1 && !s.frames);
    vivid_destroy(ui);
    vivid_editor_free(s.editor);
}

static void closed(void) {
    State s = {.rows = 1, .close = true};
    Vivid *ui = made(&s);
    CHECK(vivid_window(ui, VV_WINDOW_CLOSE) && s.asked == 1 && ui->shown.hidden);
    ui->shown.hidden = false;
    s.keep = true;
    CHECK(!vivid_window(ui, VV_WINDOW_CLOSE) && s.asked == 2 && !ui->shown.hidden);
    vivid_destroy(ui);
}

static void busy(Vivid *ui, const void *data) {
    for (unsigned i = 0; i < 40; ++i)
        VV_TEXT(ui, VV_ROOT, vivid_format(ui, "Frame %u line %u", *(const unsigned *)data, i), .height = 20);
}

static const VividSpan spans[] = {{.start = 0, .end = 200, .action = 7}};
static void idle(Vivid *ui, const void *data) {
    (void)data;
    VV_TEXT(ui, VV_ROOT,
        "\xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d \xd7\xa2\xd7\x95\xd7\x9c\xd7\x9d \xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d \xd7\xa2\xd7\x95\xd7\x9c\xd7\x9d "
                         "\xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d \xd7\xa2\xd7\x95\xd7\x9c\xd7\x9d", .key = "text",
                             .wrap = true, .width = 80, .spans = spans, .span_count = 1);
}

static unsigned followed;
static bool follow(void *data, VividEvent e) {
    (void)data;
    followed += e.kind == VV_PRESS && e.action == 7;
    return false;
}

static void shared(void) {
    unsigned n = 0;
    Vivid *a = vivid_create(&(VividApp){.view = busy}, &n);
    Vivid *b = vivid_open(a, &(VividApp){.view = idle, .update = follow}, NULL);
    CHECK(b && vivid_frame(b, 300, 200, 1, now += 0.1));
    for (; n < 700; ++n) vivid_frame(a, 300, 900, 1, now += 0.1);
    VividRect r;
    CHECK(vivid_rect(b, vivid_key("text"), &r));
    for (float y = r.y + 4; y < r.y + r.h; y += 8)
        for (float x = r.x + 2; x < r.x + r.w; x += 8) {
            vivid_mouse(b, (VividPointer){.kind = VV_POINTER_DOWN, .x = x, .y = y,
                .button = VV_PRIMARY, .clicks = 1});
            vivid_mouse(b, (VividPointer){.kind = VV_POINTER_UP, .x = x, .y = y,
                .button = VV_PRIMARY, .clicks = 1});
        }
    CHECK(followed > 10);
    vivid_destroy(b);
    vivid_destroy(a);
}

struct VvChunk { VvChunk *next; size_t used, size; _Alignas(16) unsigned char data[]; };
static bool holds(const Vivid *ui, const char *what) {
    const size_t bytes = strlen(what);
    for (const VvChunk *c = ui->arena.first; c; c = c->next)
        for (size_t i = 0; i + bytes <= c->size; ++i) if (!memcmp(c->data + i, what, bytes)) return true;
    return false;
}

static bool visible;
static void password(Vivid *ui, const void *data) {
    PasswordInput("Password", .key = "field", .editor = (VividEditor *)(uintptr_t)data, .visible = visible);
}

static void secret(void) {
    for (unsigned i = 0; i < 2; ++i) {
        visible = i;
        VividEditor *e = vivid_editor((VividEditorOptions){0});
        Vivid *ui = vivid_create(&(VividApp){.view = password}, e);
        vivid_frame(ui, 300, 200, 1, now += 0.1);
        vivid_clipboard_set(ui, "correct-horse-battery");
        CHECK(vivid_focus(ui, "field") && vivid_keyboard(ui, 'v', VV_COMMAND));
        CHECK(!strcmp(vivid_editor_text(e), "correct-horse-battery") && vv_editor_secret(e) &&
            vv_editor_focused(ui) == e);
        vivid_frame(ui, 300, 200, 1, now += 0.1);
        CHECK(holds(ui, "correct-horse-battery") == visible);
        vivid_clipboard_set(ui, "before");
        vivid_keyboard(ui, 'a', VV_COMMAND);
        vivid_keyboard(ui, 'c', VV_COMMAND);
        CHECK(!strcmp(vivid_clipboard(ui), visible ? "correct-horse-battery" : "before"));
        vivid_clipboard_set(ui, "");
        vivid_editor_set(e, "");
        vivid_frame(ui, 300, 200, 1, now += 0.1);
        CHECK(!holds(ui, "correct-horse"));
        vivid_destroy(ui);
        vivid_editor_free(e);
    }
}

static void inactive(void) {
    State s = {.rows = 1, .editor = vivid_editor((VividEditorOptions){0})};
    Vivid *ui = made(&s);
    vivid_focus(ui, "edit");
    ui->shown.active = true;
    vivid_frame(ui, 300, 200, 1, now += 0.1);
    const unsigned with = vivid_stats(ui).instances;
    CHECK(isfinite(vivid_deadline(ui)));
    ui->shown.active = false;
    vivid_frame(ui, 300, 200, 1, now += 0.01);
    CHECK(vivid_stats(ui).instances == with - 1 && !isfinite(vivid_deadline(ui)));
    vivid_destroy(ui);
    vivid_editor_free(s.editor);
}

static unsigned order[8], ordered;
static bool noted(void *data, VividEvent e) {
    (void)data;
    if (ordered < 8 && (e.kind == VV_READY || e.kind == VV_INVOKE))
        order[ordered++] = e.kind == VV_READY ? 1000 : e.action;
    return false;
}

static void launched(void) {
    const VividApp app = {.title = "Launch", .view = idle, .update = noted};
    Vivid *ui = vivid_create(&app, NULL), *second = vivid_open(ui, &app, NULL);
    ui->hub->launch = 7;
    vv_ready(ui);
    vv_ready(second);
    CHECK(ordered == 3 && order[0] == 1000 && order[1] == 7 && order[2] == 1000 && !ui->hub->launch);
    vivid_destroy(second);
    vivid_destroy(ui);
    static const char *const wrong[] = {"0", "", "x", "7x", "-1", "99999999999"};
    for (unsigned i = 0; i < 6; ++i)
        CHECK(vivid_run(&app, NULL, 3, (char *[]){"app", "--action", (char *)wrong[i], NULL}) == 2);
}

int main(void) {
    launched();
    inactive();
    resized();
    closed();
    shared();
    secret();
    return REPORT("Window");
}
