static bool tree_has(Vivid *ui, const char *text) {
    FILE *file = tmpfile();
    if (!file || !vivid_tree(ui, file)) return false;
    const long size = ftell(file);
    char *tree = calloc((size_t)size + 1, 1);
    rewind(file);
    const bool found = fread(tree, 1, (size_t)size, file) == (size_t)size && strstr(tree, text);
    free(tree);
    fclose(file);
    return found;
}

static void finding(void) {
    State s = {0};
    Vivid *ui = open(&s, (VividCodeEditor){.language = VV_LANGUAGE_C, .height = 200});
    VividEditor *e = s.editor;
    put(e, "|cat dog Cat\nbird cat\ncat");
    key(ui, 'f', VV_COMMAND);
    frame(ui);
    CHECK(tree_has(ui, "\"Find\"") && !vivid_focused(ui, "code"));
    type(ui, "cat");
    CHECK(tree_has(ui, "1 of 4") && now_is(e, "|cat| dog Cat\nbird cat\ncat"));
    key(ui, VV_ENTER, 0);
    CHECK(tree_has(ui, "2 of 4") && now_is(e, "cat dog |Cat|\nbird cat\ncat"));
    key(ui, VV_ENTER, VV_SHIFT);
    key(ui, VV_ENTER, VV_SHIFT);
    CHECK(tree_has(ui, "4 of 4") && now_is(e, "cat dog Cat\nbird cat\n|cat|"));
    CHECK(vivid_activate(ui, "Match case"));
    frame(ui);
    CHECK(tree_has(ui, "of 3"));
    type(ui, "x");
    CHECK(tree_has(ui, "No results") && s.changes == 0);
    key(ui, VV_ESCAPE, 0);
    frame(ui);
    CHECK(vivid_focused(ui, "code") && !tree_has(ui, "\"Find\""));
    vivid_editor_select(e, 0, 3);
    vivid_code_find(ui, vivid_key("code"), true);
    frame(ui);
    frame(ui);
    CHECK(tree_has(ui, "1 of 3") && tree_has(ui, "Replace all"));
    key(ui, VV_TAB, 0);
    for (int i = 0; i < 8 && !tree_has(ui, "wolf"); ++i) {
        vivid_text(ui, "wolf");
        frame(ui);
        if (!tree_has(ui, "wolf")) key(ui, VV_TAB, 0);
    }
    CHECK(tree_has(ui, "wolf"));
    CHECK(vivid_activate(ui, "Replace"));
    frame(ui);
    CHECK(!strcmp(vivid_editor_text(e), "wolf dog Cat\nbird cat\ncat"));
    CHECK(vivid_activate(ui, "Replace all"));
    frame(ui);
    CHECK(!strcmp(vivid_editor_text(e), "wolf dog Cat\nbird wolf\nwolf") && s.changes == 2);
    CHECK(vivid_editor_undo(e) && !strcmp(vivid_editor_text(e), "wolf dog Cat\nbird cat\ncat"));
    CHECK(vv_find_text("aXbx", 4, "xb", 2, 0, false) == 1 &&
        vv_find_text("aXbx", 4, "xb", 2, 0, true) == SIZE_MAX);
    CHECK(vv_find_text("ab", 2, "abc", 3, 0, false) == SIZE_MAX &&
        vv_find_text("ab", 2, "b", 1, 5, false) == SIZE_MAX);
    vivid_destroy(ui);
    vivid_editor_free(e);
}

static void problems(void) {
    State s = {0};
    const VividDiagnostic found[] = {
        {2, 0, 0, VV_SEVERITY_INFO, "The whole line"}, {0, 4, 7, VV_SEVERITY_WARNING, "Never read"},
        {0, 4, 7, VV_SEVERITY_ERROR, "Not declared"}, {900, 0, 1, VV_SEVERITY_ERROR, "Gone"},
        {1, 50, 90, (VividSeverity)77, NULL},
    };
    Vivid *ui = open(&s, (VividCodeEditor){.language = VV_LANGUAGE_C, .height = 200, .diagnostics = found,
        .diagnostic_count = 5});
    put(s.editor, "int foo = 1;\n\nreturn 0;|");
    frame(ui);
    CHECK(tree_has(ui, "The whole line"));
    key(ui, VV_F8, 0);
    CHECK(vivid_editor_selection(s.editor).head == 4 && tree_has(ui, "Not declared"));
    key(ui, VV_F8, 0);
    CHECK(vivid_editor_selection(s.editor).head == 13 && tree_has(ui, "2 errors, 1 warning, 1 note"));
    key(ui, VV_F8, VV_SHIFT);
    CHECK(vivid_editor_selection(s.editor).head == 4);
    VividRect at;
    CHECK(vivid_editor_rect(ui, vivid_key("code"), 5, &at) && vivid_editor_at(ui, vivid_key("code"),
        (VividPoint){at.x + 1, at.y + 5}) == 5);
    vivid_editor_select(s.editor, 13, 13);
    frame(ui);
    vivid_pointer(ui, at.x, at.y + 5, -1);
    frame(ui);
    CHECK(!tree_has(ui, "Not declared") && vivid_deadline(ui) < now + 0.5);
    now += 0.4;
    frame(ui);
    CHECK(tree_has(ui, "Not declared"));
    vivid_pointer(ui, at.x + 200, at.y + 5, -1);
    frame(ui);
    CHECK(!tree_has(ui, "Not declared"));
    vivid_destroy(ui);
    vivid_editor_free(s.editor);
}

static void press(Vivid *ui, float x, float y, int button) {
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = x, .y = y,
        .button = (VividButton)button, .clicks = 1});
    frame(ui);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_UP, .x = x, .y = y,
        .button = (VividButton)button, .clicks = 1});
    frame(ui);
}

static void pointer(void) {
    State s = {0};
    Vivid *ui = open(&s, (VividCodeEditor){.language = VV_LANGUAGE_C, .height = 200});
    VividEditor *e = s.editor;
    char text[4096] = "";
    for (int i = 0; i < 60; ++i) strcat(text, i % 2 ? "\tint value;\n" : "int other;\n");
    vivid_editor_set(e, text);
    vivid_editor_select(e, 0, 0);
    frame(ui);
    VividRect first, next, third, second, tabbed;
    const VividKey id = vivid_key("code");
    CHECK(vivid_editor_rect(ui, id, 0, &first) && vivid_editor_rect(ui, id, 1, &next) &&
        vivid_editor_rect(ui, id, 2, &third) && vivid_editor_rect(ui, id, 11, &second) &&
        vivid_editor_rect(ui, id, 12, &tabbed));
    NEAR(second.y - first.y, 20);
    const float wide = next.x - first.x;
    if (fabsf(third.x - next.x - wide) < 0.01f) NEAR(tabbed.x - first.x, 4 * wide);
    else CHECK(tabbed.x > first.x);
    press(ui, first.x + 1, second.y + 5, VV_PRIMARY);
    CHECK(vivid_editor_selection(e).head == 11);
    press(ui, first.x - 25, first.y + 5, VV_PRIMARY);
    CHECK(vivid_editor_selection(e).anchor == 0 && vivid_editor_selection(e).head == 11 &&
        vivid_focused(ui, "code"));
    CHECK(vivid_wheel(ui, first.x - 25, first.y + 5, 100));
    frame(ui);
    NEAR(vivid_scroll_offset(ui, vivid_subkey(id, "scroll")).y, 100);
    CHECK(vivid_wheel(ui, first.x + 25, first.y + 5, 5000));
    frame(ui);
    NEAR(vivid_scroll_offset(ui, vivid_subkey(id, "scroll")).y,
        vivid_scroll_limit(ui, vivid_subkey(id, "scroll")).y);
    vivid_scroll_set(ui, vivid_subkey(id, "scroll"), (VividPoint){0, 0});
    frame(ui);
    vivid_editor_set(e, "ab");
    vivid_editor_select(e, 0, 0);
    frame(ui);
    frame(ui);
    press(ui, first.x + 100, first.y + 120, VV_PRIMARY);
    CHECK(vivid_editor_selection(e).head == 2);
    s.options.alt = "Script";
    frame(ui);
    CHECK(tree_has(ui, "\"Script\""));
    s.options.alt = NULL;
    s.options.height = 0;
    vivid_editor_set(e, "a\nb\nc\nd\ne");
    frame(ui);
    NEAR(rect_of(ui, "code").h, 5 * 20 + 16);
    vivid_editor_set(e, "ab");
    frame(ui);
    NEAR(rect_of(ui, "code").h, 20 + 16);
    s.options.height = 200;
    frame(ui);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = first.x, .y = first.y + 5,
        .button = VV_SECONDARY, .clicks = 1});
    frame(ui);
    CHECK(vivid_editor_selection(e).head == 0 && tree_has(ui, "Select all"));
    key(ui, VV_ESCAPE, 0);
    vivid_destroy(ui);
    vivid_editor_free(e);
}

static void modes(void) {
    State s = {0};
    s.editor = vivid_editor((VividEditorOptions){.multiline = true});
    put(s.editor,
        "|one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen\nend");
    Vivid *ui = open(&s, (VividCodeEditor){.height = 200, .readonly = true, .placeholder = "Empty"});
    const VividKey id = vivid_key("code");
    vivid_text(ui, "x");
    key(ui, VV_ENTER, 0);
    key(ui, VV_BACKSPACE, 0);
    key(ui, VV_DELETE, 0);
    key(ui, 'k', VV_COMMAND | VV_SHIFT);
    key(ui, VV_UP, VV_ALT | VV_SHIFT);
    CHECK(!vivid_compose(ui, "ka", 2, 2) || !strncmp(vivid_editor_text(s.editor), "one two", 7));
    CHECK(s.changes == 0 && vivid_editor_length(s.editor) == 110);
    key(ui, VV_RIGHT, VV_SHIFT);
    key(ui, 'x', VV_COMMAND);
    CHECK(!strcmp(vivid_clipboard(ui), "o") && s.changes == 0);
    key(ui, VV_TAB, 0);
    CHECK(vivid_focused(ui, "next"));
    VividRect a, b;
    CHECK(vivid_editor_rect(ui, id, 107, &a));
    NEAR(a.h, 20);
    s.options.wrap = true;
    s.options.readonly = false;
    frame(ui);
    CHECK(vivid_editor_rect(ui, id, 107, &b) && b.y > a.y + 15);
    vivid_focus(ui, "code");
    key(ui, 'z', VV_ALT);
    CHECK(vivid_editor_rect(ui, id, 107, &b) && b.y == a.y);
    vivid_text(ui, "!");
    CHECK(s.changes == 1);
    vivid_focus(ui, "next");
    for (int i = 0; i < 5; ++i) frame(ui);
    CHECK(!vivid_changed(ui) && vivid_deadline(ui) > now + 60);
    s.options.disabled = true;
    frame(ui);
    CHECK(!vivid_focus(ui, "code") || !vivid_focused(ui, "code"));
    vivid_destroy(ui);
    vivid_editor_free(s.editor);
}

static void spans(const VividEditor *e, size_t start, size_t end, void (*span)(void *, VividSpan),
                  void *sink, void *context) {
    (void)e;
    ++*(unsigned *)context;
    span(sink, (VividSpan){.start = start, .end = end + 100, .ink = VV_COLOR(0xff0000)});
    span(sink, (VividSpan){.start = 5, .end = 2});
}

static void limits(void) {
    State s = {0};
    const size_t big = 300000;
    char *text = malloc(big + 1);
    memset(text, '(', big);
    text[big] = 0;
    const VividMark marks[] = {{0, 5, VV_COLOR(0xff0000)}, {big - 1, SIZE_MAX, VV_COLOR(0xff0000)},
        {9, 2, VV_COLOR(0)}};
    unsigned calls = 0;
    Vivid *ui = open(&s, (VividCodeEditor){.language = VV_LANGUAGE_C, .marks = marks, .mark_count = 3,
        .size = NAN, .tab = 900, .rows = 5});
    NEAR(rect_of(ui, "code").h, 5 * 20 + 16);
    vivid_editor_set(s.editor, text);
    frame(ui);
    type(ui, "a");
    vivid_editor_set(s.editor, "\t\t\xe6\x97\xa5\t|\n\n\n");
    frame(ui);
    s.options.highlight = spans;
    s.options.highlight_context = &calls;
    s.options.language = (VividLanguage)400;
    frame(ui);
    CHECK(calls > 0 && s.changes == 1);
    CHECK(vivid_codeeditor(ui, VV_ROOT, (VividCodeEditor){0}) == VV_NONE);
    CHECK(!vivid_editor_rect(ui, vivid_key("nothing"), 0, &(VividRect){0}) &&
        vivid_editor_at(ui, vivid_key("nothing"), (VividPoint){0}) == SIZE_MAX);
    vivid_code_find(ui, vivid_key("nothing"), false);
    vivid_code_find(NULL, 0, false);
    frame(ui);
    size_t count;
    const VividSpan *found = vv_code_spans(ui, VV_LANGUAGE_C, "int x = 1;", 10, &count);
    CHECK(count == 2 && found[0].start == 0 && found[0].end == 3 && found[1].start == 8 && found[1].end == 9);
    CHECK(!vv_code_spans(ui, VV_LANGUAGE_C, "", 0, &count) && count == 0 &&
        !vv_code_spans(ui, VV_LANGUAGE_NONE, "int", 3, &count));
    vivid_destroy(ui);
    vivid_editor_free(s.editor);
    free(text);
}
