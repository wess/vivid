static VividChatMessage turn;
static bool block;
static void message_scene(Vivid *ui, VividId parent) {
    VV_INSIDE(vivid_chatmessage(ui, parent, turn)) if (block) PushButton("Copy",
        .key = "copy", .action = OTHER);
}

static void messages(Vivid *ui) {
    const VividKey text = vivid_key("turn"), row = sub("turn", "message");
    wide = 900;
    turn = (VividChatMessage){.text = "Hello **there**\nnext", .key = "turn",
        .meta = "09:12", .action = TOLD};
    block = false;
    stage(ui, message_scene);
    CHECK(has(ui, "\"You\"") && has(ui, "09:12") && has(ui, "Hello there\\u000anext"));
    VividRect r = of(ui, text), whole = of(ui, row);
    CHECK(r.w < 200 && r.x > 700 && whole.w == 900);
    char words[2000];
    for (size_t i = 0; i + 1 < sizeof(words); ++i) words[i] = i % 7 == 6 ? ' ' : 'w';
    words[sizeof(words) - 1] = 0;
    turn.text = words;
    settle(ui);
    CHECK(of(ui, text).w <= 560 - 24 + 0.5f && of(ui, text).w > 400);
    turn.role = VV_CHAT_ASSISTANT;
    turn.text = "Hello\nnext";
    settle(ui);
    CHECK(has(ui, "Assistant") && has(ui, "Hello next"));
    NEAR(of(ui, text).x, 34);
    NEAR(of(ui, text).w, 866);
    turn.no_avatar = true;
    turn.name = "Meadow";
    settle(ui);
    NEAR(of(ui, text).x, 0);
    CHECK(has(ui, "Meadow") && !has(ui, "Assistant"));
    turn = (VividChatMessage){.text = "Rules", .key = "turn", .role = VV_CHAT_SYSTEM};
    settle(ui);
    CHECK(has(ui, "System"));
    turn.role = VV_CHAT_TOOL;
    settle(ui);
    CHECK(has(ui, "\"Tool\"") && idle(ui));
    turn.role = (VividChatRole)99;
    settle(ui);
    CHECK(has(ui, "Assistant"));
    turn = (VividChatMessage){.text = "Half of", .key = "turn", .role = VV_CHAT_ASSISTANT,
        .error = "The connection closed."};
    block = true;
    settle(ui);
    CHECK(has(ui, "Half of") && has(ui, "The connection closed.") && has(ui, "\"alert\""));
    CHECK(rect_of(ui, "copy").y > of(ui, text).y + 30);
    turn.streaming = true;
    turn.error = NULL;
    settle(ui);
    CHECK(!vivid_changed(ui) && isfinite(vivid_deadline(ui)));
    turn = (VividChatMessage){.key = "turn", .role = VV_CHAT_ASSISTANT};
    block = false;
    settle(ui);
    CHECK(!shown(ui, text) && idle(ui));
    turn.text = "![a tracker](https://a.dev/pixel.png) and <img src=\"https://a.dev/b.png\">";
    settle(ui);
    CHECK(has(ui, "a tracker") && !has(ui, "\"image\"") && idle(ui) && ui->loading == 0);
    wide = 500;
}
