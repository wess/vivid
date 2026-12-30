static const VividSource places[] = {
    {"Read replicas", "https://a.dev/replicas", "A replica that lags."}, {"config.toml", "/srv/config.toml",
    NULL}, {NULL, "c.html", ""},
};
static VividCitation mark;
static void citation_scene(Vivid *ui, VividId parent) { Row() vivid_citation(ui, parent, mark); }
static void citations(Vivid *ui) {
    const VividKey cite = vivid_key("cite");
    mark = (VividCitation){.number = 3, .label = "Read replicas", .key = "cite", .action = TOLD, .index = 7};
    stage(ui, citation_scene);
    CHECK(has(ui, "Source 3, Read replicas") && of(ui, cite).h >= 24 && of(ui, cite).w < 150);
    press(ui, cite);
    vivid_focus_key(ui, cite);
    key(ui, VV_ENTER, 0);
    CHECK(sent[VV_PRESS] == 2 && last.index == 7 && last.key == cite);
    mark.disabled = true;
    settle(ui);
    press(ui, cite);
    CHECK(sent[VV_PRESS] == 2);
    mark = (VividCitation){.number = UINT32_MAX, .key = "cite",
        .label = "A name that is so long that it can't be shown in one small chip at the end of a sentence"};
    settle(ui);
    CHECK(of(ui, cite).w <= 240 && of(ui, cite).h < 24 && has(ui, "4294967295"));
    press(ui, cite);
    CHECK(sent[VV_PRESS] == 2 && idle(ui));
}

static VividSources group;
static void sources_scene(Vivid *ui, VividId parent) {
    vivid_sources(ui, parent, group);
    PushButton("Next", .key = "next");
}

static VividKey place(size_t i) { return vivid_indexkey(sub("from", "source"), i); }
static void source_lists(Vivid *ui) {
    group = (VividSources){.sources = places, .count = 3, .title = "Sources", .key = "from", .action = TOLD};
    stage(ui, sources_scene);
    CHECK(has(ui, "Read replicas") && has(ui, "https://a.dev/replicas") && has(ui, "\"Sources\"") &&
        !has(ui, "that lags"));
    group.excerpts = true;
    settle(ui);
    CHECK(has(ui, "A replica that lags."));
    press(ui, place(1));
    CHECK(sent[VV_PRESS] == 1 && last.index == 1 && !strcmp(said, "/srv/config.toml") &&
        last.key == vivid_key("from"));
    press(ui, place(0));
    CHECK(sent[VV_PRESS] == 2 && last.index == 0 && !strcmp(said, "https://a.dev/replicas"));
    vivid_blur(ui);
    key(ui, VV_TAB, 0);
    CHECK(vivid_key_focused(ui, place(0)));
    key(ui, VV_DOWN, 0);
    key(ui, VV_DOWN, 0);
    CHECK(vivid_key_focused(ui, place(2)));
    key(ui, VV_ENTER, 0);
    CHECK(sent[VV_PRESS] == 3 && last.index == 2 && !strcmp(said, "c.html"));
    key(ui, VV_HOME, 0);
    CHECK(vivid_key_focused(ui, place(0)));
    key(ui, VV_UP, 0);
    CHECK(vivid_key_focused(ui, place(2)));
    key(ui, VV_TAB, 0);
    CHECK(vivid_focused(ui, "next"));
    group.disabled = true;
    settle(ui);
    press(ui, place(1));
    CHECK(sent[VV_PRESS] == 3);
    group.disabled = false;
    group.action = 0;
    settle(ui);
    CHECK(!shown(ui, place(1)) && has(ui, "config.toml"));
    group.sources = NULL;
    settle(ui);
    CHECK(!has(ui, "config.toml") && idle(ui));
}
