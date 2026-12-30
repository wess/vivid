static size_t oldest = 1000;
static VividTurn ask_turn(Vivid *ui, size_t index, void *data) {
    (void)data;
    const size_t name = oldest + index;
    return (VividTurn){.role = name % 2 ? VV_CHAT_ASSISTANT : VV_CHAT_USER,
        .text = vivid_format(ui, "Turn %zu", name)};
}

static uint64_t ask_name(size_t index, void *data) { (void)data; return oldest + index; }

static VividRect named(Vivid *ui, size_t name) {
    return of(ui, vivid_subkey(vivid_indexkey(sub("chat", "turn"), name), "message"));
}

static void chat_callbacks(Vivid *ui) {
    oldest = 1000;
    chat = (VividChatView){.count = 30, .turn = ask_turn, .identify = ask_name};
    stage(ui, chat_scene);
    CHECK(has(ui, "Turn 1029") && !has(ui, "Turn 1001") && at_end(ui));
    vivid_focus_key(ui, vivid_key("chat"));
    key(ui, VV_HOME, 0);
    settle(ui);
    const float y = named(ui, 1001).y;
    oldest = 900;
    chat.count = 130;
    settle(ui);
    NEAR(named(ui, 1001).y, y);
    CHECK(!vivid_chatview_following(ui, vivid_key("chat")));
    chat.count = 131;
    settle(ui);
    CHECK(at_end(ui) && has(ui, "Turn 1030"));
    chat = (VividChatView){.count = 5, .empty = "Nothing"};
    settle(ui);
    CHECK(has(ui, "Nothing"));
}

static void chat_switches(Vivid *ui) {
    VividChat *a = talk(80), *b = talk(50);
    chat = (VividChatView){.chat = a};
    stage(ui, chat_scene);
    vivid_focus_key(ui, vivid_key("chat"));
    key(ui, VV_HOME, 0);
    settle(ui);
    CHECK(!at_end(ui));
    chat.chat = b;
    settle(ui);
    CHECK(at_end(ui) && shown(ui, turn_key(49)) && vivid_chatview_following(ui, vivid_key("chat")));
    chat = (VividChatView){0};
    settle(ui);
    vivid_chat_free(a);
    vivid_chat_free(b);
}

static void chat_long(Vivid *ui) {
    VividChat *c = talk(10000);
    chat = (VividChatView){.chat = c};
    stage(ui, chat_scene);
    CHECK(built > 0 && built < 20 && !vivid_stats(ui).overflow && vivid_stats(ui).nodes < 600);
    vivid_focus_key(ui, vivid_key("chat"));
    for (int i = 0; i < 40; ++i) {
        wheel(ui, 200, 200, i % 2 ? -9000.f * (float)i : 4000);
        CHECK(built < 60 && text_of(ui, vivid_virtuallist_view(ui, vivid_key("chat")).first).h > 0);
    }
    key(ui, VV_HOME, 0);
    settle(ui);
    CHECK(shown(ui, turn_key(0)));
    key(ui, VV_END, 0);
    settle(ui);
    CHECK(shown(ui, turn_key(9999)) && at_end(ui) && idle(ui));
    vivid_chat_reply(c);
    for (int i = 0; i < 20000; ++i)
        vivid_chat_write(c, i % 9 ? "Another line of the answer. " : "\n\n## Part\n\n");
    vivid_chat_end(c, NULL);
    for (int i = 0; i < 30; ++i) frame(ui);
    CHECK(at_end(ui) && !vivid_stats(ui).overflow && vivid_stats(ui).nodes < 6000 && idle(ui));
    chat = (VividChatView){0};
    settle(ui);
    vivid_chat_free(c);
}

static void chat_rests(Vivid *ui) {
    VividChat *c = talk(30);
    chat = (VividChatView){.chat = c};
    stage(ui, chat_scene);
    CHECK(idle(ui));
    vivid_chat_reply(c);
    settle(ui);
    CHECK(!vivid_changed(ui) && isfinite(vivid_deadline(ui)));
    vivid_focus_key(ui, vivid_key("chat"));
    key(ui, VV_HOME, 0);
    settle(ui);
    CHECK(idle(ui));
    key(ui, VV_END, 0);
    vivid_chat_write(c, "Done.");
    vivid_chat_end(c, NULL);
    settle(ui);
    CHECK(idle(ui));
    chat = (VividChatView){0};
    settle(ui);
    vivid_chat_free(c);
}

static void every_scene(Vivid *ui, VividId parent) {
    chat_scene(ui, parent);
    vivid_composer(ui, parent, prompt);
    vivid_modelpicker(ui, parent, picker);
    vivid_modelsettings(ui, parent, tune);
    vivid_toolcall(ui, parent, call);
    vivid_sources(ui, parent, group);
    TokenMeter("Context", .used = 95, .limit = 100);
    TokenMeter(NULL, .used = 80, .limit = 100);
    Cost("Today", .usage = {5, 5, 5}, .breakdown = true);
    Thinking(NULL);
}

static void audited(Vivid *ui) {
    VividChat *c = talk(4);
    const VividToolUse uses[] = {{.name = "one", .arguments = "{\"a\": 1}", .result = "No such file",
        .status = VV_TOOL_FAILED, .open = true}};
    vivid_chat_add(c, (VividTurn){.role = VV_CHAT_SYSTEM, .text = "Be `brief` and [kind](x)."});
    vivid_chat_add(c, (VividTurn){.role = VV_CHAT_ASSISTANT, .text = "Yes", .reasoning = "Hm [x](y)",
        .reasoning_open = true, .error = "Broken", .tools = uses, .tool_count = 1,
        .sources = places, .source_count = 3});
    chat = (VividChatView){.chat = c, .action = TOLD, .height = 900, .pending = "Working"};
    prompt = (VividComposer){.key = "prompt", .busy = true, .attachments = true,
        .hint = "Enter sends", .action = TOLD};
    picker = (VividModelPicker){.label = "Model", .key = "model", .models = kinds, .count = 3,
        .selected = "small", .action = TOLD};
    tune = (VividModelSettings){.key = "tune", .action = TOLD};
    call = (VividToolCall){.name = "call", .key = "tool", .arguments = "[1, \"b\", null]", .result = "ok",
        .status = VV_TOOL_DONE, .open = true, .action = TOLD};
    group = (VividSources){.sources = places, .count = 3, .title = "Sources", .key = "from",
        .excerpts = true, .action = TOLD};
    high = 2000;
    for (int dark = 0; dark < 2; ++dark) {
        vivid_theme_scheme(ui, dark ? VV_SCHEME_DARK : VV_SCHEME_LIGHT);
        stage(ui, every_scene);
        VividDevFinding found[32];
        const size_t count = vivid_dev_audit(ui, found, 32);
        CHECK(!count);
        for (size_t i = 0; i < count && i < 32; ++i)
            fprintf(stderr, "%s: %s (%s \"%s\")\n", found[i].rule, found[i].message,
                found[i].element, found[i].text);
    }
    vivid_theme_scheme(ui, VV_SCHEME_LIGHT);
    high = 500;
    chat = (VividChatView){0};
    scene = NULL;
    settle(ui);
    vivid_chat_free(c);
}
