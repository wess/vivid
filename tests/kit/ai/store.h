static void storing(void) {
    VividChat *c = vivid_chat();
    CHECK(c && !vivid_chat_count(c) && !vivid_chat_turn(c, 0));
    CHECK(!vivid_chat_write(c, "late") && !vivid_chat_think(c, "late") && !vivid_chat_end(c, NULL));
    char name[] = "Ada", path[] = "a.c";
    const VividToolUse uses[] = {{.name = "read", .arguments = path, .status = VV_TOOL_RUNNING, .open = true},
        {.name = "write"}};
    const VividSource from[] = {{"Title", "location", NULL}};
    CHECK(vivid_chat_add(c, (VividTurn){.role = VV_CHAT_USER, .text = "Hi", .name = name, .tools = uses,
        .tool_count = 2, .sources = from, .source_count = 1}));
    *name = *path = 'x';
    const VividTurn *t = vivid_chat_turn(c, 0);
    CHECK(!strcmp(t->name, "Ada") && !strcmp(t->text, "Hi") && !t->meta && !t->reasoning && !t->error);
    CHECK(t->tool_count == 2 && !strcmp(t->tools[0].arguments, "a.c") &&
        t->tools[0].status == VV_TOOL_RUNNING && t->tools[0].open && !t->tools[1].result);
    CHECK(t->source_count == 1 && !strcmp(t->sources[0].location, "location") && !t->sources[0].excerpt);

    CHECK(vivid_chat_reply(c) && vivid_chat_count(c) == 2);
    CHECK(vivid_chat_think(c, "Hm") && vivid_chat_think(c, "m") && vivid_chat_write(c, "One") &&
        vivid_chat_write(c, " two") && vivid_chat_write(c, ""));
    t = vivid_chat_turn(c, 1);
    CHECK(t->role == VV_CHAT_ASSISTANT && t->streaming && !strcmp(t->text, "One two") &&
        !strcmp(t->reasoning, "Hmm"));
    VividTurn next = *t;
    next.tools = uses;
    next.tool_count = 1;
    const uint64_t id = vv_chat_name(c, 1);
    CHECK(vivid_chat_set(c, 1, next) && vv_chat_name(c, 1) == id && id != vv_chat_name(c, 0));
    CHECK(vivid_chat_write(c, "!"));
    t = vivid_chat_turn(c, 1);
    CHECK(!strcmp(t->text, "One two!") && !strcmp(t->reasoning, "Hmm") && t->tool_count == 1);
    for (int i = 0; i < 20000; ++i) vivid_chat_write(c, "word ");
    CHECK(strlen(vivid_chat_turn(c, 1)->text) == 8 + 100000);
    CHECK(vivid_chat_end(c, "It broke") && !vivid_chat_turn(c, 1)->streaming &&
        !strcmp(vivid_chat_turn(c, 1)->error, "It broke"));
    CHECK(!vivid_chat_write(c, "late") && !vivid_chat_end(c, NULL));
    CHECK(!vivid_chat_set(c, 2, next) && !vivid_chat_add(NULL, next));
    CHECK(!vivid_chat_add(c, (VividTurn){.tools = uses, .tool_count = SIZE_MAX}) && vivid_chat_count(c) == 2);
    CHECK(vivid_chat_add(c, (VividTurn){.tool_count = 5, .source_count = 5}) &&
        !vivid_chat_turn(c, 2)->tool_count);
    vivid_chat_clear(c);
    CHECK(!vivid_chat_count(c) && vivid_chat_add(c, (VividTurn){.text = "New"}) && vv_chat_name(c, 0) > id);
    vivid_chat_free(c);
    vivid_chat_free(NULL);
    vivid_chat_clear(NULL);
}
