static void pressing(void) {
    static const char text[] =
        "# Title\n[first](https://a.dev) and [second](b.html)\n\n- [ ] `open`\n- [x] done\n\nEnd ![Map](map.png) here ![Other](x.png)";
    State s = {0};
    Vivid *ui = open_reader(&s, (VividMarkdownView){.text = text, .action = MARK});
    CHECK(tree_has(ui, "\"heading\"") && tree_has(ui, "\"Title\"") && tree_has(ui, "first and second") &&
        !tree_has(ui, "https://a.dev"));
    CHECK(tree_has(ui, "\"checkbox\"") && tree_has(ui, "\"open\"") && !tree_has(ui, "`"));
    VividRect r;
    const VividKey links = part("text", text, "[first]");
    CHECK(vivid_rect(ui, links, &r));
    press(ui, r.x + 5, r.y + 8, VV_PRIMARY, 0);
    CHECK(s.links == 1 && !strcmp(s.text, "https://a.dev"));
    press(ui, r.x + r.w - 5, r.y + 8, VV_PRIMARY, 0);
    CHECK(s.links == 1);
    vivid_focus_key(ui, links);
    key(ui, VV_RIGHT, 0);
    key(ui, VV_ENTER, 0);
    CHECK(s.links == 2 && !strcmp(s.text, "b.html"));
    key(ui, VV_RIGHT, 0);
    key(ui, VV_LEFT, 0);
    key(ui, VV_SPACE, 0);
    CHECK(s.links == 3 && !strcmp(s.text, "https://a.dev"));
    CHECK(tap(ui, part("task", text, "- [ ]")));
    CHECK(s.changes == 1 && s.value == 1 && strstr(s.text, "- [x] `open`") && strlen(s.text) == strlen(text));
    CHECK(tap(ui, part("task", text, "- [x]")));
    CHECK(s.changes == 2 && s.value == 0 && strstr(s.text, "- [ ] `open`\n- [ ] done"));
    s.reader.disabled = true;
    frame(ui);
    CHECK(vivid_rect(ui, part("task", text, "- [ ]"), &r));
    press(ui, r.x + 5, r.y + 5, VV_PRIMARY, 0);
    press(ui, r.x + 5, r.y - 30, VV_PRIMARY, 0);
    CHECK(s.changes == 2 && s.links == 3);
    s.reader.disabled = false;
    s.reader.lines = 5;
    frame(ui);
    CHECK(tree_has(ui, "done") && !tree_has(ui, "End "));
    press(ui, r.x + 5, r.y + 5, VV_PRIMARY, 0);
    CHECK(s.changes == 2);
    s.reader.lines = 0;
    frame(ui);
    CHECK(tree_has(ui, "Map") && tree_has(ui, "End ") && s.pictures == 0);
    s.reader.image = picture;
    s.reader.image_context = &s;
    frame(ui);
    CHECK(s.pictures == 2 && vivid_rect(ui, vivid_key("picture"), &r) && r.w == 40 && tree_has(ui, "Other"));
    vivid_destroy(ui);
}

static void reading(void) {
    static const char text[] =
        "Some text\nover lines\n\n```c\nint x = 1;\n```\n\n| Name | Count |\n|---|--:|\n| Ada | 3 |\n\n> quote\n\n---\n";
    State s = {0};
    Vivid *ui = open_reader(&s, (VividMarkdownView){.text = text});
    CHECK(tree_has(ui, "Some text over lines") && tree_has(ui, "\"table\"") && tree_has(ui, "\"Ada\"") &&
        tree_has(ui, "\"separator\""));
    CHECK(vivid_activate(ui, "Copy code"));
    frame(ui);
    CHECK(!strcmp(vivid_clipboard(ui), "int x = 1;"));
    const float before = rect_of(ui, "read").h;
    s.reader.breaks = true;
    s.reader.no_copy = true;
    for (int i = 0; i < 400; ++i) frame(ui);
    CHECK(tree_has(ui, "Some text\\" "u000aover lines") && !tree_has(ui, "Copy code"));
    CHECK(rect_of(ui, "read").h > before + 10);
    CHECK(!vivid_changed(ui) && vivid_deadline(ui) > now + 60);
    s.reader.text = NULL;
    frame(ui);
    CHECK(rect_of(ui, "read").h == 0);
    s.reader.text = "\xff\xfe**\xe6\x97**\n\x01|\n|-|";
    frame(ui);
    CHECK(rect_of(ui, "read").h > 0);
    vivid_destroy(ui);
}

static bool readable(VividColor ink, VividColor ground) { return vivid_contrast(ink, ground) >= 4.5f; }

static void contrast(void) {
    State s = {0};
    Vivid *ui = open_reader(&s, (VividMarkdownView){.text = "- [ ] [a](b)\n- [ ] c\n- [x] `d`",
        .action = MARK});
    const char *text = s.reader.text;
    VividRect first, second;
    CHECK(vivid_rect(ui, part("task", text, "- [ ] ["), &first) &&
        vivid_rect(ui, part("task", text, "- [ ] c"), &second));
    CHECK(first.w >= 24 && first.h >= 24 && second.y - first.y >= 24);
    for (unsigned dark = 0; dark < 2; ++dark) {
        vivid_theme_scheme(ui, dark ? VV_SCHEME_DARK : VV_SCHEME_LIGHT);
        const VividTheme *t = vivid_theme(ui);
        const VvMarkStyle m = vv_mark_style(ui, 14, (VividColor){0}, (VividColor){0});
        const VividColor grounds[] = {t->body, t->surface, m.code}, solid = vivid_alpha(m.marked, 1);
        for (unsigned i = 0; i < 3; ++i) {
            CHECK(readable(m.ink, grounds[i]) && readable(m.dimmed, grounds[i]) &&
                readable(m.link, grounds[i]));
            for (int k = 0; k < VV_TOKENS; ++k)
                CHECK(readable(vivid_token_color(ui, (VividToken)k), grounds[i]));
            CHECK(i == 2 || readable(m.marked_ink, vivid_mix(grounds[i], solid, m.marked.a)));
        }
        VividColor custom[VV_TOKENS] = {[VV_TOKEN_KEYWORD] = VV_COLOR(0x808080),
            [VV_TOKEN_STRING] = VV_YELLOW}, colors[VV_TOKENS];
        vv_code_colors(ui, custom, grounds, 3, colors);
        CHECK(!memcmp(&colors[VV_TOKEN_KEYWORD], &custom[VV_TOKEN_KEYWORD], sizeof(*colors)) &&
            readable(colors[VV_TOKEN_STRING], grounds[1]));
        CHECK(readable(colors[VV_TOKEN_COMMENT], grounds[2]));
        vv_code_colors(ui, custom, grounds, 3, custom);
        CHECK(!memcmp(custom, colors, sizeof(colors)));
    }
    vivid_destroy(ui);
}

static void wheels(void) {
    char text[600] = "```\n";
    memset(text + 4, 'w', 300);
    strcpy(text + 304, "\n```\n");
    for (int i = 0; i < 60; ++i) strcat(text, "\n\na");
    State s = {0};
    Vivid *ui = open_reader(&s, (VividMarkdownView){.text = text});
    const VividKey view = vivid_subkey(part("text", text, "```"), "view");
    CHECK(vivid_scroll_limit(ui, view).x > 100 && vivid_scroll_limit(ui, vivid_key("page")).y > 100);
    vivid_scroll(ui, 100, 25, 0, 40, 0);
    frame(ui);
    NEAR(vivid_scroll_offset(ui, vivid_key("page")).y, 40);
    NEAR(vivid_scroll_offset(ui, view).x, 0);
    vivid_scroll_set(ui, vivid_key("page"), (VividPoint){0, 0});
    frame(ui);
    vivid_scroll(ui, 100, 25, 30, 0, 0);
    vivid_scroll(ui, 100, 25, 0, 30, VV_SHIFT);
    frame(ui);
    NEAR(vivid_scroll_offset(ui, view).x, 60);
    vivid_destroy(ui);
}

static void huge(void) {
    State s = {0};
    const size_t room = 4000000;
    char *text = malloc(room);
    size_t n = 0;
    for (int i = 0; i < 20000; ++i)
        n += (size_t)snprintf(text + n, room - n, "Paragraph %d has *some* words.\n\n- item\n\n", i);
    Vivid *ui = open_reader(&s, (VividMarkdownView){.text = text, .action = MARK});
    for (int i = 0; i < 5; ++i) frame(ui);
    CHECK(tree_has(ui, "Paragraph 3 has some words.") && !tree_has(ui, "Paragraph 900 "));
    CHECK(vivid_stats(ui).nodes < 8000);
    const VividPoint end = vivid_scroll_limit(ui, vivid_key("page"));
    CHECK(end.y > 100000);
    vivid_scroll_set(ui, vivid_key("page"), end);
    for (int i = 0; i < 10; ++i) {
        frame(ui);
        vivid_scroll_set(ui, vivid_key("page"), vivid_scroll_limit(ui, vivid_key("page")));
    }
    frame(ui);
    CHECK(tree_has(ui, "Paragraph 19999 has some words."));
    CHECK(!tree_has(ui, "Paragraph 3 "));
    n = (size_t)snprintf(text, room, "| a | b |\n|---|---|\n");
    for (int i = 0; i < 20000; ++i) n += (size_t)snprintf(text + n, room - n, "| row %d | x |\n", i);
    s.reader.text = text;
    vivid_scroll_set(ui, vivid_key("page"), (VividPoint){0, 0});
    for (int i = 0; i < 5; ++i) frame(ui);
    CHECK(tree_has(ui, "row 3\"") && !tree_has(ui, "row 5000\"") && vivid_stats(ui).nodes < 8000);
    vivid_destroy(ui);
    free(text);
}
