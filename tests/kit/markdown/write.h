static void put(VividEditor *e, const char *marked) {
    char text[1024];
    size_t n = 0, ends[2] = {0, 0}, bars = 0;
    for (const char *p = marked; *p; ++p) {
        if (*p == '|' && bars < 2) ends[bars++] = n;
        else text[n++] = *p;
    }
    text[n] = 0;
    vivid_editor_set(e, text);
    vivid_editor_select(e, ends[0], bars > 1 ? ends[1] : ends[0]);
}

static bool now_is(const VividEditor *e, const char *marked) {
    char text[1024];
    const VividRange r = vivid_editor_selection(e);
    const size_t low = r.anchor < r.head ? r.anchor : r.head, high = r.anchor < r.head ? r.head : r.anchor;
    snprintf(text, sizeof(text), "%.*s|%.*s%s%s", (int)low, vivid_editor_text(e), (int)(high - low),
        vivid_editor_text(e) + low, high > low ? "|" : "", vivid_editor_text(e) + high);
    if (strcmp(text, marked)) fprintf(stderr, "is     %s\nwanted %s\n", text, marked);
    return !strcmp(text, marked);
}

static Vivid *open_writer(State *s, VividMarkdownEditor p) {
    p.key = "write";
    p.action = MARK;
    p.editor = p.editor ? p.editor : vivid_editor((VividEditorOptions){0});
    s->writer = p;
    Vivid *ui = open(s);
    vivid_focus(ui, "write");
    frame(ui);
    return ui;
}

static void shut(Vivid *ui, State *s) {
    vivid_destroy(ui);
    vivid_editor_free(s->writer.editor);
}

typedef struct { const char *before; int key; unsigned modifiers; const char *after; } Stroke;
static void strokes(Vivid *ui, State *s, const Stroke *all, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        put(s->writer.editor, all[i].before);
        frame(ui);
        key(ui, all[i].key, all[i].modifiers);
        CHECK(now_is(s->writer.editor, all[i].after));
    }
}

static void writing(void) {
    State s = {0};
    Vivid *ui = open_writer(&s, (VividMarkdownEditor){0});
    static const Stroke lists[] = {
        {"- a|", VV_ENTER, 0, "- a\n- |"}, {"- a|b", VV_ENTER, 0, "- a\n- |b"}, {"  * a|", VV_ENTER, 0,
        "  * a\n  * |"}, {"- [x] a|", VV_ENTER, 0, "- [x] a\n- [ ] |"}, {"9. a|", VV_ENTER, 0, "9. a\n10. |"},
        {"1) a|", VV_ENTER, 0, "1) a\n2) |"}, {"> a|", VV_ENTER, 0, "> a\n> |"}, {"> > - a|", VV_ENTER, 0,
        "> > - a\n> > - |"}, {"- a\n- |", VV_ENTER, 0, "- a\n|"}, {"- a\n- [ ] |", VV_ENTER, 0, "- a\n|"},
        {"> - |", VV_ENTER, 0, "> |"}, {"> |", VV_ENTER, 0, "|"}, {"plain|", VV_ENTER, 0, "plain\n|"},
        {"  in|", VV_ENTER, 0, "  in\n  |"}, {"- |a|b", VV_ENTER, 0, "- \n|b"}, {"```\n- a|", VV_ENTER, 0,
        "```\n- a\n|"}, {"```\n  a|\n```", VV_ENTER, 0, "```\n  a\n  |\n```"}, {"- a|", VV_ENTER, VV_SHIFT,
        "- a\n|"}, {"- |a", VV_BACKSPACE, 0, "|a"}, {"> |a", VV_BACKSPACE, 0, "|a"}, {"  1. [ ] |a",
        VV_BACKSPACE, 0, "|a"}, {"- a|", VV_BACKSPACE, 0, "- |"}, {"# |a", VV_BACKSPACE, 0, "#|a"},
        {"- a|", VV_TAB, 0, "    - a|"}, {"    - a|", VV_TAB, VV_SHIFT, "- a|"}, {"- a|", VV_TAB, VV_SHIFT,
        "- a|"}, {"ab|", VV_TAB, 0, "ab  |"}, {"|- a\n- b|", VV_TAB, 0, "|    - a\n    - b|"},
        {"  a|", VV_TAB, VV_SHIFT, "a|"}, {"- |a", VV_LEFT, 0, "- |a"}, {"- ```c|", VV_ENTER, 0,
        "- ```c\n  |"}, {"> ```\n> a|", VV_ENTER, 0, "> ```\n> a\n> |"}, {"x\n- |a", VV_LEFT, 0, "x|\n- a"},
        {"x|\n- a", VV_RIGHT, 0, "x\n- |a"}, {"x\n- |a", VV_LEFT, VV_SHIFT, "x|\n- |a"},
    };
    strokes(ui, &s, lists, sizeof(lists) / sizeof(*lists));
    static const Stroke marks[] = {
        {"a |b c| d", 'b', VV_COMMAND, "a **|b c|** d"}, {"a **|b c|** d", 'b', VV_COMMAND, "a |b c| d"},
        {"a |**b c**| d", 'b', VV_COMMAND, "a |b c| d"}, {"one tw|o x", 'i', VV_COMMAND, "one *tw|o* x"},
        {"one *tw|o* x", 'i', VV_COMMAND, "one tw|o x"}, {"a |", 'b', VV_COMMAND, "a **|**"}, {"a **|**", 'b',
        VV_COMMAND, "a |"}, {"**|a|**", 'i', VV_COMMAND, "***|a|***"}, {"***|a|***", 'i', VV_COMMAND,
        "**|a|**"}, {"***|a|***", 'b', VV_COMMAND, "*|a|*"}, {"|a|", 'e', VV_COMMAND, "`|a|`"},
        {"|a\nb|", 'b', VV_COMMAND, "|a\nb|"}, {"a |b| c", 'k', VV_COMMAND, "a [b](|) c"}, {"a |", 'k',
        VV_COMMAND, "a [|]()"}, {"- [ ] a|", VV_ENTER, VV_COMMAND, "- [x] a|"}, {"1. [X] a|", VV_ENTER,
        VV_COMMAND, "1. [ ] a|"},
    };
    strokes(ui, &s, marks, sizeof(marks) / sizeof(*marks));
    CHECK(vivid_editor_undo(s.writer.editor) && now_is(s.writer.editor, "1. [X] a|"));
    const unsigned before = s.changes;
    CHECK(s.submits == 0);
    put(s.writer.editor, "a|");
    frame(ui);
    key(ui, VV_ENTER, VV_COMMAND);
    CHECK(s.submits == 1 && !strcmp(s.text, "a") && s.changes == before);
    type(ui, "bc");
    CHECK(s.changes == before + 2 && !strcmp(s.text, "abc"));
    CHECK(!vivid_markdown_mark(NULL, "*") && !vivid_markdown_mark(s.writer.editor, "") &&
        !vivid_markdown_mark(s.writer.editor, "123456789"));
    CHECK(!vivid_markdown_link(NULL) && !vivid_markdown_task(NULL, 0) &&
        !vivid_markdown_task(s.writer.editor, 0) && !vivid_markdown_task(s.writer.editor, 99));
    key(ui, VV_ESCAPE, 0);
    key(ui, VV_TAB, 0);
    CHECK(vivid_focused(ui, "next") && !strcmp(vivid_editor_text(s.writer.editor), "abc"));
    shut(ui, &s);
}

static VividRect place(Vivid *ui, size_t offset) {
    VividRect r = {0};
    CHECK(vivid_editor_rect(ui, vivid_key("write"), offset, &r));
    return r;
}

static void showing(void) {
    State s = {0};
    Vivid *ui = open_writer(&s, (VividMarkdownEditor){0});
    VividEditor *e = s.writer.editor;
    put(e, "|x\n**b** c\n# Head\n- [ ] task\n[go](https://a.dev) z\n```c\nint a;\n```\nend");
    frame(ui);
    frame(ui);
    const char *text = vivid_editor_text(e);
    const size_t bold = 2, head = (size_t)(strstr(text, "# H") - text),
        task = (size_t)(strstr(text, "- [") - text), link = (size_t)(strstr(text, "[go") - text);
    const VividRect hidden = place(ui, bold + 2), title = place(ui, head + 2);
    NEAR(hidden.x, place(ui, bold).x);
    NEAR(place(ui, bold + 5).x - place(ui, bold + 3).x, 0);
    CHECK(title.h > hidden.h && title.x == hidden.x);
    vivid_editor_select(e, bold, bold);
    frame(ui);
    CHECK(place(ui, bold + 2).x > hidden.x + 8);
    vivid_editor_select(e, 0, head + 1);
    frame(ui);
    CHECK(place(ui, bold + 2).x > hidden.x + 8 && place(ui, head + 2).x > title.x + 8);
    vivid_focus(ui, "next");
    frame(ui);
    NEAR(place(ui, bold + 2).x, hidden.x);
    NEAR(place(ui, head + 2).x, title.x);
    const VividRect item = place(ui, task + 6);
    CHECK(item.x > hidden.x + 20);
    vivid_editor_select(e, task + 7, task + 7);
    vivid_focus(ui, "write");
    frame(ui);
    NEAR(place(ui, task + 6).x, item.x);
    s.changes = 0;
    press(ui, item.x - 14, item.y + item.h / 2, VV_PRIMARY, 0);
    CHECK(s.changes == 1 && strstr(s.text, "- [x] task") && vivid_editor_selection(e).head == task + 7);
    press(ui, item.x - 14, item.y + item.h / 2, VV_PRIMARY, 0);
    CHECK(s.changes == 2 && strstr(s.text, "- [ ] task"));
    const VividRect go = place(ui, link + 1);
    press(ui, go.x + 4, go.y + go.h / 2, VV_PRIMARY, VV_COMMAND);
    CHECK(s.links == 1 && !strcmp(s.text, "https://a.dev") && vivid_editor_selection(e).head == task + 7);
    press(ui, go.x + 100, go.y + go.h / 2, VV_PRIMARY, VV_COMMAND);
    CHECK(s.links == 1);
    press(ui, go.x + 2, go.y + go.h / 2, VV_PRIMARY, 0);
    CHECK(s.links == 1 && vivid_editor_selection(e).head >= link &&
        vivid_editor_selection(e).head <= link + 3);
    vivid_editor_select(e, 0, 0);
    vivid_focus(ui, "next");
    frame(ui);
    const float tall = place(ui, head + 2).h;
    vivid_editor_select(e, 0, 0);
    vivid_editor_insert(e, "```\n");
    frame(ui);
    frame(ui);
    CHECK(place(ui, head + 6).h < tall && place(ui, head + 6).x > place(ui, head + 4).x);
    shut(ui, &s);
}

static void reading_only(void) {
    State s = {0};
    s.writer.editor = vivid_editor((VividEditorOptions){.multiline = true});
    put(s.writer.editor, "|[go](https://a.dev) **z**\n- [ ] task");
    Vivid *ui = open_writer(&s, (VividMarkdownEditor){.editor = s.writer.editor, .readonly = true,
        .rows = 10, .bare = true});
    NEAR(rect_of(ui, "write").h, 10 * 24 + 24);
    const VividRect go = place(ui, 1), box = place(ui, strlen("[go](https://a.dev) **z**\n- [ ] "));
    NEAR(go.x, place(ui, 0).x);
    press(ui, go.x + 4, go.y + 10, VV_PRIMARY, 0);
    CHECK(s.links == 1 && !strcmp(s.text, "https://a.dev"));
    press(ui, box.x - 14, box.y + 10, VV_PRIMARY, 0);
    vivid_text(ui, "x");
    key(ui, VV_ENTER, 0);
    key(ui, VV_ENTER, VV_COMMAND);
    key(ui, 'b', VV_COMMAND);
    key(ui, 'k', VV_COMMAND);
    key(ui, VV_BACKSPACE, 0);
    CHECK(!s.changes && strstr(vivid_editor_text(s.writer.editor), "- [ ] task") &&
        vivid_focused(ui, "write"));
    key(ui, 'a', VV_COMMAND);
    key(ui, 'c', VV_COMMAND);
    CHECK(!strcmp(vivid_clipboard(ui), vivid_editor_text(s.writer.editor)));
    key(ui, VV_TAB, 0);
    CHECK(vivid_focused(ui, "next"));
    for (int i = 0; i < 5; ++i) frame(ui);
    CHECK(!vivid_changed(ui) && vivid_deadline(ui) > now + 60);
    s.writer.disabled = true;
    s.links = 0;
    frame(ui);
    press(ui, go.x + 4, go.y + 10, VV_PRIMARY, 0);
    CHECK(!s.links && !vivid_focused(ui, "write"));
    shut(ui, &s);
}

static void edges(void) {
    State s = {0};
    Vivid *ui = open_writer(&s, (VividMarkdownEditor){.placeholder = "Write", .size = NAN, .tab = 500});
    VividEditor *e = s.writer.editor;
    for (int i = 0; i < 400; ++i) frame(ui);
    s.writer.alt = "Minutes";
    frame(ui);
    CHECK(tree_has(ui, "\"Minutes\""));
    s.writer.alt = NULL;
    put(e, "one two|");
    frame(ui);
    const VividRect at = place(ui, 1);
    press(ui, at.x, at.y + 8, VV_SECONDARY, 0);
    CHECK(tree_has(ui, "Select all") && vivid_editor_selection(e).head <= 1);
    key(ui, VV_ESCAPE, 0);
    s.writer.rows = 12;
    frame(ui);
    frame(ui);
    press(ui, at.x + 50, at.y + 150, VV_PRIMARY, 0);
    CHECK(vivid_editor_selection(e).head == 7);
    s.writer.rows = 0;
    vivid_editor_set(e, "a\nb\nc\nd");
    frame(ui);
    NEAR(rect_of(ui, "write").h, 4 * 24 + 24);
    vivid_editor_set(e, "a");
    frame(ui);
    NEAR(rect_of(ui, "write").h, 24 + 24);
    const size_t big = 200000;
    char *text = malloc(big + 1);
    memset(text, '>', big);
    text[big] = 0;
    vivid_editor_set(e, text);
    frame(ui);
    type(ui, "a");
    memset(text, '*', big);
    vivid_editor_set(e, text);
    frame(ui);
    type(ui, "a");
    memset(text, '\n', big);
    vivid_editor_set(e, text);
    frame(ui);
    type(ui, "- a");
    CHECK(s.changes == 5);
    vivid_editor_set(e, "- \xe6\x97\xa5\xe6\x9c\xac **\xf0\x9f\x8e\x89** [\xcc\x81](\xcc\x81)");
    for (size_t i = 0; i <= vivid_editor_length(e); ++i) {
        vivid_editor_select(e, i, i);
        key(ui, VV_RIGHT, 0);
        key(ui, VV_BACKSPACE, 0);
        vivid_editor_undo(e);
    }
    CHECK(vivid_markdowneditor(ui, VV_ROOT, (VividMarkdownEditor){0}) == VV_NONE);
    free(text);
    shut(ui, &s);
}
