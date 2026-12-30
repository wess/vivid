#include "check.h"

#include "../src/internal.h"

typedef struct {
    char log[512];
    const char *stop;
    VividEvent last;
    char letter;
    uint64_t capture;
    bool before, gone, off, layer, spare, eats;
} State;

static State s;
static double now = 1;
static void frame(Vivid *ui) { vivid_frame(ui, 300, 200, 1, now += 0.01); }

static void note(const char *who, const VividEvent *e) {
    static const char *const names[VV_EVENT_KINDS] = {
        [VV_PRESS] = "press", [VV_KEY_DOWN] = "key", [VV_KEY_UP] = "keyup", [VV_POINTER_DOWN] = "down",
            [VV_POINTER_UP] = "up", [VV_INVOKE] = "invoke", [VV_OUTSIDE] = "out", [VV_OUTSIDE_UP] = "outup",
            [VV_KEY_BEFORE] = "before", [VV_KEY_AFTER] = "after", [VV_FOCUS_LOST] = "lost",
            [VV_WHEEL] = "wheel", [VV_TEXT_INPUT] = "text", [VV_FOCUS] = "focus"};
    const size_t n = strlen(s.log);
    if (names[e->kind])
        snprintf(s.log + n, sizeof(s.log) - n, "%s%s:%s%s", n ? " " : "", who, names[e->kind],
            e->capture ? "!" : "");
}

static bool handler(Vivid *ui, const VividEvent *e, void *context) {
    const char *who = context;
    (void)ui;
    if (e->kind == VV_HOVER || e->kind == VV_POINTER_MOVE) return false;
    note(who, e);
    s.last = *e;
    s.letter = e->text ? *e->text : 0;
    if (e->kind == VV_KEY_BEFORE) return s.before;
    if (e->capture) return s.stop && !strcmp(who, s.stop);
    return s.eats;
}

static bool update(void *data, VividEvent e) {
    (void)data;
    if (e.kind == VV_READY || e.kind == VV_HOVER || e.kind == VV_POINTER_MOVE || e.kind == VV_WAITING)
        return false;
    note("app", &e);
    s.last = e;
    return false;
}

static void view(Vivid *ui, const void *data) {
    (void)data;
    const VividId page = VV_NODE(ui, VV_ROOT, .key = "page", .handler = handler, .context = "page",
        .capture = s.capture, .width = 300, .height = 200);
    const VividId box = VV_NODE(ui, page, .key = "box", .handler = handler, .context = "box",
        .capture = s.capture, .width = 100, .height = 60);
    if (!s.gone)
        VV_NODE(ui, box, .key = "in", .handler = handler, .context = "in", .focusable = true,
            .disabled = s.off, .width = 50, .height = 20);
    if (s.spare) VV_NODE(ui, page, .key = "spare", .focusable = true, .width = 50, .height = 20);
    VV_NODE(ui, page, .key = "ear", .handler = handler, .context = "ear", .width = 20, .height = 20,
            .listen = VV_LISTEN(VV_KEY_BEFORE) | VV_LISTEN(VV_KEY_AFTER) | VV_LISTEN(VV_FOCUS_LOST));
    VV_NODE(ui, page, .key = "quiet", .action = 7, .width = 20, .height = 20,
        .listen = VV_LISTEN(VV_OUTSIDE) | VV_LISTEN(VV_OUTSIDE_UP));
    if (s.layer)
        VV_NODE(ui, page, .key = "layer", .layer = 1, .anchor = VV_AT_POINT, .x = 200, .y = 100, .width = 50,
            .height = 50, .handler = handler, .context = "layer");
}

static bool said(const char *want) {
    const bool same = !strcmp(s.log, want);
    if (!same) fprintf(stderr, "said \"%s\", not \"%s\"\n", s.log, want);
    s.log[0] = 0;
    return same;
}

static Vivid *made(State start) {
    s = start;
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, &s);
    frame(ui);
    return ui;
}

static void keys(void) {
    Vivid *ui = made((State){.capture = VV_LISTEN(VV_KEY_DOWN) | VV_LISTEN(VV_KEY_UP) | VV_LISTEN(VV_INVOKE) |
        VV_LISTEN(VV_TEXT_INPUT)});
    vivid_focus(ui, "in");
    s.log[0] = 0;
    vivid_keystroke(ui, (VividKeystroke){.key = 'q', .text = "q", .repeat = true});
    CHECK(s.last.keyboard == 'q' && s.last.repeat && s.last.target == vivid_key("in") &&
        s.last.action == 0 && s.letter == 'q');
    CHECK(said("ear:before page:key! box:key! in:key box:key page:key app:key ear:after"));
    vivid_text(ui, "q");
    CHECK(said("page:text! box:text! in:text box:text page:text"));
    vivid_key_up(ui, 'q', 0);
    CHECK(said("page:keyup! box:keyup! in:keyup box:keyup page:keyup app:keyup"));
    s.stop = "box";
    CHECK(vivid_keyboard(ui, 'q', 0) && said("ear:before page:key! box:key! ear:after"));
    CHECK(vivid_keyboard(ui, VV_TAB, 0) && vivid_focused(ui, "in") &&
        said("ear:before page:key! box:key! ear:after"));
    s.stop = NULL;
    vivid_bind(ui, "cmd-j", 5, NULL);
    s.eats = true;
    CHECK(vivid_keyboard(ui, 'j', VV_COMMAND) && s.last.kind == VV_KEY_AFTER && s.last.action == 5);
    CHECK(said("ear:before page:invoke! box:invoke! in:invoke ear:after"));
    s.stop = "page";
    CHECK(vivid_keyboard(ui, 'j', VV_COMMAND) && said("ear:before page:invoke! ear:after"));
    s.before = true;
    CHECK(vivid_keyboard(ui, 'j', VV_COMMAND) && said("ear:before"));
    CHECK(vivid_keyboard(ui, 'x', 0) && said("ear:before"));
    s = (State){.capture = 0};
    frame(ui);
    vivid_bind(ui, "j k", 5, NULL);
    vivid_keyboard(ui, 'j', 0);
    CHECK(said("ear:before"));
    vivid_poll(ui, now += 2);
    CHECK(said("in:key box:key page:key app:key in:text box:text page:text ear:after"));
    vivid_destroy(ui);
}

static void pointer(Vivid *ui, VividEventKind kind, float x, float y, VividButton button) {
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_MOVE, .x = x, .y = y});
    vivid_mouse(ui, (VividPointer){.kind = kind, .x = x, .y = y, .button = button,
        .first = kind == VV_POINTER_DOWN});
}

static void presses(void) {
    Vivid *ui = made((State){.capture = VV_LISTEN(VV_POINTER_DOWN) | VV_LISTEN(VV_POINTER_UP) |
        VV_LISTEN(VV_WHEEL), .stop = "box"});
    pointer(ui, VV_POINTER_DOWN, 10, 10, VV_PRIMARY);
    CHECK(said("page:down! box:down!") && !vivid_focused(ui, "in") && !ui->primary_down && s.last.first);
    pointer(ui, VV_POINTER_UP, 10, 10, VV_PRIMARY);
    CHECK(said("page:up! box:up!"));
    CHECK(vivid_scroll(ui, 10, 10, 0, 5, 0) && said("page:wheel! box:wheel!"));
    s.stop = NULL;
    pointer(ui, VV_POINTER_DOWN, 10, 10, VV_PRIMARY);
    CHECK(said("page:down! box:down! app:out in:focus box:focus page:focus in:down box:down page:down") &&
        vivid_focused(ui, "in"));
    s.stop = "page";
    pointer(ui, VV_POINTER_UP, 10, 10, VV_PRIMARY);
    CHECK(said("page:up!") && !ui->primary_down && !ui->capture && !ui->armed);
    vivid_destroy(ui);
}

static void outside(void) {
    Vivid *ui = made((State){0});
    const VividRect quiet = rect_of(ui, "quiet");
    pointer(ui, VV_POINTER_DOWN, 10, 10, VV_SECONDARY);
    CHECK(said("app:out in:down box:down page:down") && s.last.button == VV_SECONDARY);
    pointer(ui, VV_POINTER_UP, 10, 10, VV_SECONDARY);
    CHECK(said("app:outup in:up box:up page:up"));
    pointer(ui, VV_POINTER_DOWN, quiet.x + 5, quiet.y + 5, VV_PRIMARY);
    CHECK(said("page:focus page:down"));
    pointer(ui, VV_POINTER_UP, 290, 190, VV_PRIMARY);
    CHECK(said("app:outup page:up"));
    s.layer = true;
    frame(ui);
    pointer(ui, VV_POINTER_DOWN, 290, 190, VV_PRIMARY);
    CHECK(said("layer:out app:out page:focus page:down"));
    pointer(ui, VV_POINTER_UP, 290, 190, VV_PRIMARY);
    s.log[0] = 0;
    pointer(ui, VV_POINTER_DOWN, 210, 110, VV_PRIMARY);
    CHECK(said("app:out layer:down page:down"));
    vivid_destroy(ui);
}

static void lost(void) {
    Vivid *ui = made((State){0});
    vivid_focus(ui, "in");
    s.log[0] = 0;
    s.gone = true;
    frame(ui);
    CHECK(said("ear:lost") && s.last.target == vivid_key("in"));
    frame(ui);
    CHECK(said(""));
    s.gone = false;
    frame(ui);
    vivid_focus(ui, "in");
    s.log[0] = 0;
    s.off = true;
    frame(ui);
    CHECK(said("ear:lost"));
    s.off = false;
    s.spare = true;
    frame(ui);
    vivid_focus(ui, "in");
    vivid_blur(ui);
    s.log[0] = 0;
    frame(ui);
    CHECK(said(""));
    vivid_focus(ui, "in");
    s.gone = true;
    vivid_focus(ui, "spare");
    s.log[0] = 0;
    frame(ui);
    CHECK(said(""));
    vivid_destroy(ui);
}

static void idle(Vivid *ui, const void *data) {
    (void)data;
    VV_NODE(ui, VV_ROOT, .key = "a", .focusable = true, .width = 50, .height = 20);
}

static void free_of_cost(void) {
    Vivid *ui = vivid_create(&(VividApp){.view = idle}, NULL);
    frame(ui);
    CHECK(!ui->listens && !ui->captures);
    vivid_destroy(ui);
}

int main(void) {
    keys();
    presses();
    outside();
    lost();
    free_of_cost();
    return REPORT("Listening");
}
