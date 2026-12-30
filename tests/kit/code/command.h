static void put(VividEditor *e, const char *marked) {
    char text[512];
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

static void commands(void) {
    VividEditor *e = vivid_editor((VividEditorOptions){.multiline = true});
    put(e, "|a\n  b\n\nc|");
    CHECK(vivid_code_comment(e, VV_LANGUAGE_C) && now_is(e, "|// a\n//   b\n\n// c|"));
    CHECK(vivid_code_comment(e, VV_LANGUAGE_C) && now_is(e, "|a\n  b\n\nc|"));
    put(e, "  a|b");
    CHECK(vivid_code_comment(e, VV_LANGUAGE_PYTHON) && now_is(e, "  # a|b"));
    CHECK(vivid_code_comment(e, VV_LANGUAGE_PYTHON) && now_is(e, "  a|b"));
    CHECK(vivid_editor_undo(e) && now_is(e, "  # a|b"));
    CHECK(!vivid_code_comment(e, VV_LANGUAGE_JSON) && !vivid_code_comment(NULL, VV_LANGUAGE_C));
    put(e, "|a\n\n  b|\nc");
    CHECK(vivid_code_indent(e, 0, false) && now_is(e, "|    a\n\n    b|\nc"));
    CHECK(vivid_code_outdent(e, 0) && now_is(e, "|a\n\nb|\nc"));
    CHECK(!vivid_code_outdent(e, 0));
    put(e, "\t\ta|");
    CHECK(vivid_code_outdent(e, 4) && now_is(e, "\ta|") &&
        vivid_code_indent(e, 4, true) && now_is(e, "\t\ta|"));
    put(e, "one\ntw|o\nthree");
    CHECK(vivid_code_move(e, true) && now_is(e, "tw|o\none\nthree") && !vivid_code_move(e, true));
    CHECK(vivid_code_move(e, false) && vivid_code_move(e, false) && now_is(e, "one\nthree\ntw|o") &&
        !vivid_code_move(e, false));
    put(e, "|one\ntwo\n|three");
    CHECK(vivid_code_move(e, false) && now_is(e, "three\n|one\ntwo|"));
    put(e, "a|b\nc");
    CHECK(vivid_code_duplicate(e, false) && now_is(e, "ab\na|b\nc"));
    CHECK(vivid_code_duplicate(e, true) && now_is(e, "ab\na|b\nab\nc"));
    CHECK(vivid_code_delete(e) && now_is(e, "ab\na|b\nc") && vivid_code_delete(e) && now_is(e, "ab\nc|"));
    CHECK(vivid_code_delete(e) && now_is(e, "a|b") && vivid_code_delete(e) && now_is(e, "|") &&
        !vivid_code_delete(e));
    vivid_editor_free(e);
    e = vivid_editor((VividEditorOptions){.multiline = true, .limit = 8});
    put(e, "abc\nd|ef");
    CHECK(!vivid_code_duplicate(e, false) && !vivid_code_indent(e, 4, false) && vivid_code_move(e, true) &&
        now_is(e, "d|ef\nabc"));
    vivid_editor_free(e);
    e = vivid_editor((VividEditorOptions){.multiline = true, .readonly = true});
    put(e, "a\n|b");
    CHECK(!vivid_code_move(e, true) && !vivid_code_delete(e) && !vivid_code_duplicate(e, true) &&
        !vivid_code_comment(e, VV_LANGUAGE_C));
    vivid_editor_free(e);
}
