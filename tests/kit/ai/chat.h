static VividChatView chat;
static unsigned built;
static void foot(Vivid *ui, VividId parent, size_t index, void *data) {
    CHECK(data == &chat);
    built++;
    VV_NODE(ui, parent, .id = vivid_indexkey(77, index), .height = 1);
}

static void chat_scene(Vivid *ui, VividId parent) {
    built = 0;
    chat.key = "chat";
    chat.footer = foot;
    chat.data = &chat;
    vivid_chatview(ui, parent, chat);
}

static VividKey turn_key(size_t i) {
    return vivid_indexkey(sub("chat", "turn"), chat.chat ? vv_chat_name(chat.chat, i) : i);
}

static VividRect text_of(Vivid *ui, size_t i) { return of(ui, vivid_subkey(turn_key(i), "message")); }
static VividChat *talk(unsigned turns) {
    VividChat *c = vivid_chat();
    for (unsigned i = 0; i < turns; ++i) {
        char text[64];
        snprintf(text, sizeof(text), "Turn **%u**, with a few words.", i);
        vivid_chat_add(c, (VividTurn){.role = i % 2 ? VV_CHAT_ASSISTANT : VV_CHAT_USER, .text = text});
    }
    return c;
}

static bool at_end(Vivid *ui) {
    const VvRollState *s = vv_roll_state(ui, vivid_key("chat"));
    return s->offset >= s->limit - 1;
}

static double place_of(Vivid *ui) { return vv_roll_state(ui, vivid_key("chat"))->offset; }

static void chatting(Vivid *ui) {
    chat = (VividChatView){.empty = "Ask anything.", .action = TOLD};
    stage(ui, chat_scene);
    CHECK(has(ui, "Ask anything.") && has(ui, "Conversation") &&
        of(ui, vivid_key("chat")).h == 500 && idle(ui));
    VividChat *c = vivid_chat();
    chat.chat = c;
    vivid_chat_add(c, (VividTurn){.text = "Hello", .meta = "9:00"});
    settle(ui);
    CHECK(!has(ui, "Ask anything.") && has(ui, "Hello") && has(ui, "9:00") && built == 1);
    NEAR(text_of(ui, 0).y, 18);
    chat.pending = "Looking around";
    settle(ui);
    CHECK(has(ui, "Looking around") && !idle(ui));
    chat.pending = NULL;
    vivid_chat_reply(c);
    settle(ui);
    CHECK(!has(ui, "Looking around") && text_of(ui, 1).y > text_of(ui, 0).y + text_of(ui, 0).h + 17);
    vivid_chat_think(c, "Hmm");
    settle(ui);
    CHECK(has(ui, "Thinking\\u2026") || has(ui, "Thinking\u2026"));
    vivid_chat_write(c, "Because.");
    settle(ui);
    CHECK(has(ui, "\"Reasoning\"") && has(ui, "Because."));
    vivid_chat_write(c, " Caf\xc3");
    settle(ui);
    vivid_chat_write(c, "\xa9.");
    settle(ui);
    CHECK(has(ui, "Because. Caf\u00e9.") && !vivid_stats(ui).overflow);
    vivid_chat_end(c, "Lost the connection");
    settle(ui);
    CHECK(has(ui, "Lost the connection") && has(ui, "Because.") && idle(ui));
    wide = 900;
    chat.reading = 400;
    settle(ui);
    NEAR(text_of(ui, 1).w, 400);
    NEAR(text_of(ui, 1).x, 250);
    wide = 500;
    vivid_chat_clear(c);
    settle(ui);
    CHECK(has(ui, "Ask anything.") && idle(ui));
    chat = (VividChatView){0};
    settle(ui);
    vivid_chat_free(c);
}

static void chat_follows(Vivid *ui) {
    VividChat *c = talk(60);
    const VividKey id = vivid_key("chat");
    chat = (VividChatView){.chat = c, .action = TOLD};
    stage(ui, chat_scene);
    CHECK(at_end(ui) && vivid_chatview_following(ui, id) && shown(ui, turn_key(59)) &&
        !shown(ui, turn_key(5)));
    vivid_chat_reply(c);
    bool stays = true;
    for (int i = 0; i < 300; ++i) {
        vivid_chat_write(c, i % 20 ? "word " : "\n\n- item\n\n```c\nint x;\n```\n\n");
        frame(ui);
        const VividRect r = of(ui, vivid_indexkey(77, 60));
        stays = stays && at_end(ui) && fabsf(r.y + r.h - 482) < 1;
    }
    CHECK(stays && vivid_chatview_following(ui, id));
    wheel(ui, 200, 200, -30);
    settle(ui);
    CHECK(!vivid_chatview_following(ui, id) && sent[VV_WHEEL] > 0);
    wheel(ui, 200, 200, -700);
    settle(ui);
    VividRect before = text_of(ui, 60);
    stays = true;
    for (int i = 0; i < 200; ++i) {
        vivid_chat_write(c, "more words\n\n");
        frame(ui);
        stays = stays && fabsf(text_of(ui, 60).y - before.y) < 0.01f;
    }
    CHECK(stays);
    wheel(ui, 200, 200, -5000);
    wheel(ui, 200, 200, -5000);
    settle(ui);
    const size_t first = vivid_virtuallist_view(ui, id).first;
    before = text_of(ui, first + 1);
    vivid_chat_write(c, "more\n\nand more\n\n");
    vivid_chat_end(c, NULL);
    vivid_chat_add(c, (VividTurn){.role = VV_CHAT_ASSISTANT, .text = "One more thing."});
    settle(ui);
    CHECK(first < 60 && of(ui, vivid_subkey(turn_key(first + 1), "message")).y == before.y &&
        !vivid_chatview_following(ui, id));
    vivid_chat_add(c, (VividTurn){.text = "And this?"});
    vivid_chat_reply(c);
    settle(ui);
    CHECK(at_end(ui) && vivid_chatview_following(ui, id));
    wheel(ui, 200, 200, -200);
    CHECK(!vivid_chatview_following(ui, id));
    wheel(ui, 200, 200, 160);
    settle(ui);
    CHECK(vivid_chatview_following(ui, id) && at_end(ui));
    vivid_focus_key(ui, id);
    key(ui, VV_HOME, 0);
    settle(ui);
    CHECK(place_of(ui) == 0 && shown(ui, turn_key(0)) && !vivid_chatview_following(ui, id));
    key(ui, VV_PAGE_DOWN, 0);
    CHECK(place_of(ui) > 300);
    key(ui, VV_END, 0);
    settle(ui);
    CHECK(at_end(ui) && vivid_chatview_following(ui, id));
    vivid_virtuallist_show(ui, id, 10, VV_SHOW_TOP);
    settle(ui);
    CHECK(shown(ui, turn_key(10)) && vivid_virtuallist_view(ui, id).first == 10);
    vivid_chatview_follow(ui, id);
    settle(ui);
    CHECK(at_end(ui) && vivid_chatview_following(ui, id));
    wide = 300;
    settle(ui);
    CHECK(at_end(ui));
    wide = 500;
    high = 260;
    settle(ui);
    CHECK(at_end(ui) && vivid_chatview_following(ui, id));
    high = 500;
    settle(ui);
    chat = (VividChatView){0};
    settle(ui);
    vivid_chat_free(c);
}

static void chat_folds(Vivid *ui) {
    VividChat *c = talk(40);
    const VividToolUse uses[] = {{.name = "one", .arguments = "alpha"}, {.name = "two",
        .result = "omega", .open = true}};
    vivid_chat_add(c, (VividTurn){.role = VV_CHAT_ASSISTANT, .text = "Done", .reasoning = "secret *thoughts*",
        .tools = uses, .tool_count = 2});
    chat = (VividChatView){.chat = c};
    stage(ui, chat_scene);
    const VividKey why = vivid_subkey(turn_key(40), "reasoning"),
        one = vivid_indexkey(vivid_subkey(turn_key(40), "tool"), 0),
        two = vivid_indexkey(vivid_subkey(turn_key(40), "tool"), 1);
    CHECK(!has(ui, "secret") && !has(ui, "alpha") && has(ui, "omega"));
    CHECK(of(ui, why).y < of(ui, turn_key(40)).y);
    const float y = of(ui, one).y;
    press(ui, one);
    settle(ui);
    CHECK(has(ui, "alpha"));
    NEAR(of(ui, one).y, y);
    press(ui, two);
    settle(ui);
    CHECK(!has(ui, "omega"));
    press(ui, why);
    settle(ui);
    CHECK(has(ui, "secret thoughts"));
    vivid_focus_key(ui, vivid_key("chat"));
    key(ui, VV_HOME, 0);
    settle(ui);
    CHECK(!has(ui, "alpha"));
    key(ui, VV_END, 0);
    settle(ui);
    CHECK(has(ui, "alpha") && has(ui, "secret thoughts") && !has(ui, "omega"));
    press(ui, one);
    settle(ui);
    CHECK(!has(ui, "alpha") && idle(ui));
    vivid_chat_clear(c);
    settle(ui);
    vivid_chat_add(c, (VividTurn){.role = VV_CHAT_ASSISTANT, .reasoning = "secret again"});
    settle(ui);
    CHECK(!has(ui, "secret"));
    chat = (VividChatView){0};
    settle(ui);
    vivid_chat_free(c);
}

static void chat_presses(Vivid *ui) {
    VividChat *c = talk(3);
    vivid_chat_add(c, (VividTurn){.role = VV_CHAT_ASSISTANT, .text = "See [this](https://a.dev/1).",
        .sources = places, .source_count = 3});
    vivid_chat_add(c, (VividTurn){.role = VV_CHAT_USER, .text = "- [ ] a box"});
    chat = (VividChatView){.chat = c, .action = TOLD};
    stage(ui, chat_scene);
    const VividKey at = turn_key(3);
    press(ui, vivid_indexkey(vivid_subkey(at, "cite"), 1));
    CHECK(sent[VV_PRESS] == 1 && last.index == 3 && last.value == 1 && !strcmp(said, "/srv/config.toml") &&
        last.key == vivid_key("chat"));
    press(ui, vivid_indexkey(vivid_subkey(vivid_subkey(at, "sources"), "source"), 0));
    CHECK(sent[VV_PRESS] == 2 && last.index == 3 && last.value == 0 &&
        !strcmp(said, "https://a.dev/replicas"));
    vivid_focus_key(ui, vivid_indexkey(vivid_subkey(at, "text"), 0));
    key(ui, VV_ENTER, 0);
    CHECK(sent[VV_URL] == 1 && last.index == 3 && !strcmp(said, "https://a.dev/1"));
    press(ui, vivid_indexkey(vivid_subkey(turn_key(4), "task"), 0));
    CHECK(sent[VV_CHANGE] == 1 && last.index == 4 && last.value == 1 && !strcmp(said, "- [x] a box"));
    chat.disabled = true;
    settle(ui);
    press(ui, vivid_indexkey(vivid_subkey(at, "cite"), 1));
    CHECK(sent[VV_PRESS] == 2);
    chat = (VividChatView){0};
    settle(ui);
    vivid_chat_free(c);
}
