typedef struct {
    VividEditor *editor;
    VividCodeEditor options;
    unsigned changes, submits, others;
} State;
enum { EDIT = 1 };

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    VividCodeEditor p = s->options;
    p.editor = s->editor;
    p.key = "code";
    p.action = EDIT;
    Column(.padding = 10, .gap = 10, .width = VV_FILL, .align = VV_STRETCH) {
        vivid_codeeditor(ui, parent, p);
        PushButton("Next", .key = "next", .action = 2);
    }
}

static bool update(void *data, VividEvent e) {
    State *s = data;
    if (e.action != EDIT) return false;
    if (e.kind == VV_CHANGE) s->changes++;
    else if (e.kind == VV_SUBMIT) s->submits++;
    else if (e.kind != VV_FOCUS) s->others++;
    return true;
}

static double now;
static void frame(Vivid *ui) { vivid_frame(ui, 600, 500, 1, now += 0.016); }
static void type(Vivid *ui, const char *text) {
    for (; *text; ++text) { vivid_text(ui, (char[]){*text, 0}); frame(ui); }
}

static void key(Vivid *ui, int code, unsigned modifiers) {
    vivid_keyboard(ui, (VividKeyboardKey)code, modifiers);
    frame(ui);
}

static Vivid *open(State *s, VividCodeEditor options) {
    if (!s->editor) s->editor = vivid_editor((VividEditorOptions){0});
    s->options = options;
    Vivid *ui = vivid_create(&(VividApp){.title = "Code", .width = 600, .height = 500,
        .view = view, .update = update}, s);
    frame(ui);
    vivid_focus(ui, "code");
    frame(ui);
    return ui;
}

static void typing(void) {
    State s = {0};
    Vivid *ui = open(&s, (VividCodeEditor){.language = VV_LANGUAGE_C, .height = 300});
    VividEditor *e = s.editor;
    type(ui, "if (a[");
    CHECK(now_is(e, "if (a[|])"));
    type(ui, "0])");
    CHECK(now_is(e, "if (a[0])|"));
    CHECK(s.changes == 7 && s.others == 0);
    type(ui, " {");
    key(ui, VV_ENTER, 0);
    CHECK(now_is(e, "if (a[0]) {\n    |\n}"));
    type(ui, "x = \"(");
    CHECK(now_is(e, "if (a[0]) {\n    x = \"(|\"\n}"));
    type(ui, "\";");
    key(ui, VV_ENTER, 0);
    CHECK(now_is(e, "if (a[0]) {\n    x = \"(\";\n    |\n}"));
    key(ui, VV_BACKSPACE, 0);
    CHECK(now_is(e, "if (a[0]) {\n    x = \"(\";\n|\n}"));
    put(e, "f|");
    type(ui, "(");
    key(ui, VV_BACKSPACE, 0);
    CHECK(now_is(e, "f|"));
    put(e, "a |b c| d");
    type(ui, "[");
    CHECK(now_is(e, "a [|b c|] d"));
    type(ui, "'");
    CHECK(now_is(e, "a ['|b c|'] d"));
    put(e, "{\n    a;\n    |");
    frame(ui);
    type(ui, "}");
    CHECK(now_is(e, "{\n    a;\n}|"));
    put(e, "don|");
    type(ui, "'t (x");
    CHECK(now_is(e, "don't (x|"));
    put(e, "// a |");
    frame(ui);
    type(ui, "(");
    CHECK(now_is(e, "// a (|"));
    put(e, "|x");
    type(ui, "(");
    CHECK(now_is(e, "(|x"));
    put(e, "ab|");
    key(ui, VV_TAB, 0);
    CHECK(now_is(e, "ab  |"));
    put(e, "|a\nb|");
    key(ui, VV_TAB, 0);
    CHECK(now_is(e, "|    a\n    b|"));
    key(ui, VV_TAB, VV_SHIFT);
    CHECK(now_is(e, "|a\nb|"));
    key(ui, '/', VV_COMMAND);
    CHECK(now_is(e, "|// a\n// b|"));
    key(ui, 'z', VV_COMMAND);
    CHECK(now_is(e, "|a\nb|"));
    put(e, "  a|b\nc");
#if defined(__APPLE__)
    key(ui, VV_LEFT, VV_COMMAND);
    CHECK(now_is(e, "  |ab\nc"));
    key(ui, VV_LEFT, VV_COMMAND | VV_SHIFT);
#else
    key(ui, VV_HOME, 0);
    CHECK(now_is(e, "  |ab\nc"));
    key(ui, VV_HOME, VV_SHIFT);
#endif
    CHECK(now_is(e, "|  |ab\nc"));
    key(ui, VV_DOWN, VV_ALT);
    CHECK(!strcmp(vivid_editor_text(e), "c\n  ab"));
    key(ui, VV_UP, VV_ALT | VV_SHIFT);
    CHECK(!strcmp(vivid_editor_text(e), "c\n  ab\n  ab"));
    key(ui, 'k', VV_COMMAND | VV_SHIFT);
    CHECK(!strcmp(vivid_editor_text(e), "c\n  ab"));
    put(e, "a|b\nc");
    key(ui, 'l', VV_COMMAND);
    CHECK(now_is(e, "|ab\n|c"));
    put(e, "|(a[1])");
    key(ui, '\\', VV_COMMAND | VV_SHIFT);
    CHECK(now_is(e, "(a[1]|)"));
    const unsigned submits = s.submits;
    key(ui, VV_ENTER, VV_COMMAND);
    CHECK(s.submits == submits + 1 && vivid_editor_lines(e) == 1);
    key(ui, VV_ESCAPE, 0);
    key(ui, VV_TAB, 0);
    CHECK(vivid_focused(ui, "next") && now_is(e, "(a[1]|)"));
    vivid_destroy(ui);
    vivid_editor_free(e);
}
