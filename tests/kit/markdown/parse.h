static const char *row_of(Vivid *ui, const VividMarkdownRow *r) {
    static const char names[] = "bismclk-";
    const char *out = "";
    for (unsigned i = 0; i < r->run_count; ++i) {
        char flags[9] = "";
        size_t n = 0;
        for (unsigned k = 0; k < 8; ++k) if (r->runs[i].flags & (1u << k)) flags[n++] = names[k];
        flags[n] = 0;
        out = vivid_format(ui, "%s[%.*s%s%s]", out, (int)(r->runs[i].end - r->runs[i].start),
            r->text + r->runs[i].start, n ? "|" : "", flags);
    }
    return out;
}
#define ROW_IS(line, marks, expected) do { \
    const VividMarkdownRow r = vivid_markdown_row(ui, line, strlen(line), NULL, marks); \
    if (strcmp(row_of(ui, &r), expected)) fprintf(stderr, "%s gives %s\n", line, row_of(ui, &r)); \
    CHECK(!strcmp(row_of(ui, &r), expected)); \
} while (0)

static void rows(Vivid *ui) {
    ROW_IS("# A *b*", false, "[A ][b|i]");
    ROW_IS("# A *b*", true, "[# |-][A ][*|i-][b|i][*|i-]");
    ROW_IS("- [x] **do** it", false, "[do|b][ it]");
    ROW_IS("| a | b |", false, "[||-][ a ][||-][ b ][||-]");
    ROW_IS("---", true, "[---|-]");
    ROW_IS("", false, "");
    const char *text = "> see [the `docs`](example.com) now";
    const VividMarkdownRow r = vivid_markdown_row(ui, text, strlen(text), NULL, false);
    CHECK(r.line.kind == VV_LINE_TEXT && r.line.quotes == 1 && !strcmp(r.text, "see the docs now") &&
        r.bytes == 16 && r.source_bytes == strlen(text));
    CHECK(r.link_count == 1 && r.links[0].start == 6 && r.links[0].kind == VV_TO_PAGE &&
        !strcmp(vivid_markdown_target(ui, text, &r.links[0]), "example.com"));
    CHECK(vivid_markdown_source(&r, 0) == 2 && vivid_markdown_source(&r, 4) == 7 &&
        vivid_markdown_source(&r, 8) == 12 && vivid_markdown_source(&r, 16) == strlen(text));
    CHECK(vivid_markdown_shown(&r, 0) == 0 && vivid_markdown_shown(&r, 12) == 8 &&
        vivid_markdown_shown(&r, 25) == 12 && vivid_markdown_shown(&r, 999) == 16);
    CHECK(vivid_markdown_shown(NULL, 3) == 0 && vivid_markdown_source(NULL, 3) == 0);
    const VividMarkdownRow one = vivid_markdown_row(ui, "# a", 3, NULL, false),
        six = vivid_markdown_row(ui, "###### a", 8, NULL, false);
    CHECK(one.size > six.size && one.above > 0 && one.line_height > 1);
    char *longer = malloc(VV_LONG_LINE + 11);
    memset(longer, '*', VV_LONG_LINE + 10);
    const VividMarkdownRow plain = vivid_markdown_row(ui, longer, VV_LONG_LINE + 10, NULL, true);
    CHECK(plain.run_count <= 3 && plain.bytes == VV_LONG_LINE + 10);
    free(longer);
}

static void lined(Vivid *ui) {
    static const char *const text[] = {"---", "a: 1", "---", "1. one", "```c", "int a; /* b", "c */", "```", "text"};
    static const VividMarkdownKind kinds[] = {VV_LINE_FRONT, VV_LINE_FRONT, VV_LINE_FRONT, VV_LINE_ORDERED,
        VV_LINE_FENCE, VV_LINE_CODE, VV_LINE_CODE, VV_LINE_FENCE, VV_LINE_TEXT};
    VividCodeState state = {{0}}, colored = {{0}}, drawn = {{0}};
    VividCodeToken tokens[8];
    for (unsigned i = 0; i < 9; ++i) {
        const VividMarkdownLine l = vivid_markdown_line(text[i], strlen(text[i]), &state);
        CHECK(l.kind == kinds[i] && (kinds[i] != VV_LINE_CODE || l.language == VV_LANGUAGE_C));
        const size_t count = vivid_code_scan(VV_LANGUAGE_MARKDOWN, text[i],
            strlen(text[i]), &colored, tokens, 8);
        CHECK(vivid_markdown_row(ui, text[i], strlen(text[i]), &drawn, false).line.kind == kinds[i]);
        CHECK(!memcmp(&state, &colored, sizeof(state)) && !memcmp(&state, &drawn, sizeof(state)));
        if (i == 6) CHECK(count == 1 && tokens[0].kind == VV_TOKEN_COMMENT);
    }
    CHECK(vivid_markdown_line(NULL, 9, NULL).kind == VV_LINE_BLANK);
    const VividMarkdownInline in = vivid_markdown_inline(ui, "a **b** <c@d.io>", 16);
    CHECK(in.link_count == 1 && in.links[0].kind == VV_TO_MAIL &&
        !strcmp(vivid_markdown_target(ui, "a **b** <c@d.io>", in.links), "mailto:c@d.io"));
    CHECK(!vivid_markdown_inline(ui, NULL, 4).link_count && !*vivid_markdown_target(ui, NULL, NULL));
}

static void documents(void) {
    static const char text[] = "# A\n\n> - [x] b\n\n| c | d |\n|--:|---|\n| 1 | 2 |\n\n```js\nlet e\n```\n";
    VividMarkdown *doc = vivid_markdown();
    size_t count = 9;
    CHECK(!vivid_markdown_blocks(doc, &count) && !count);
    CHECK(vivid_markdown_set(doc, text, sizeof(text) - 1, false) &&
        vivid_markdown_set(doc, text, sizeof(text) - 1, false));
    const VividMarkdownBlock *b = vivid_markdown_blocks(doc, &count);
    CHECK(count == 4 && b[0].kind == VV_BLOCK_HEADING && b[0].level == 1 && !strcmp(b[0].prose.text, "A"));
    CHECK(b[1].task && b[1].checked && b[1].depth == 2 && b[1].nest[0].mark == '>' &&
        b[1].nest[1].mark == '-' && text[b[1].box] == 'x');
    CHECK(b[2].kind == VV_BLOCK_TABLE && b[2].head && b[2].rows == 2 && b[2].columns == 2 &&
        !strcmp(b[2].cells[3].text, "2") && b[2].aligns[0] == VV_TEXT_END);
    CHECK(b[3].kind == VV_BLOCK_CODE && b[3].language == VV_LANGUAGE_JAVASCRIPT &&
        !strcmp(b[3].prose.text, "let e"));
    CHECK(!vivid_markdown_set(doc, NULL, 3, false) && !vivid_markdown_set(doc, text, (size_t)1 << 40,
        false) && !vivid_markdown_set(NULL, text, 1, false));
    CHECK(vivid_markdown_blocks(doc, &count) && count == 4);
    CHECK(vivid_markdown_set(doc, NULL, 0, false) && (vivid_markdown_blocks(doc, &count), !count));
    char deep[3000];
    memset(deep, '>', sizeof(deep));
    CHECK(vivid_markdown_set(doc, deep, sizeof(deep), true));
    b = vivid_markdown_blocks(doc, &count);
    CHECK(count == 1 && b[0].depth <= 16);
    vivid_markdown_free(doc);
    vivid_markdown_free(NULL);
}

static void parsed(Vivid *ui, const void *data) {
    (void)data;
    rows(ui);
    lined(ui);
}

static void parsing(void) {
    Vivid *ui = vivid_create(&(VividApp){.view = parsed}, NULL);
    vivid_frame(ui, 300, 200, 1, 1);
    vivid_destroy(ui);
    documents();
}
