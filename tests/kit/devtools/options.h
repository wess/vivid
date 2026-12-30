static void marks(Vivid *ui, const void *data) {
    const unsigned *turn = data;
    Row(.width = VV_FILL, .height = VV_FILL, .align = VV_STRETCH) {
        Column(.key = "page", .width = VV_FLEX(1), .align = VV_START) {
            VV_DEV_ATTRIBUTE(ui, parent, "record", "%u", 41 + *turn);
            VV_DEV_ATTRIBUTE(ui, parent, "record", "%u", 42 + *turn);
            PushButton("Save", .key = "save", .variant = VV_LIGHT, .size = VV_SM, .color = VV_RED,
                .full = true, .icon = "check");
            ValueSlider("Level", .key = "slider", .value = 0.77f, .max = 3.5f);
            PasswordInput("Password", .key = "password", .value = "hunter2000", .note = "Eight\nletters");
            Label("Plain", .key = "plain", .color = VV_COLOR(0x1971c2));
        }
        DevTools(.key = "tools", .width = 620);
    }
}

static bool given(Vivid *ui, const char *key, const char *want) {
    const VvElement *e = element(ui, key);
    const char *at = e ? vv_dev_tree_text(&panel(ui)->tree, e->options) : "";
    for (uint32_t i = 0; e && i < e->option_count; ++i, at += strlen(at) + 1)
        if (!strcmp(at, want)) return true;
    return false;
}

static void pick_component(Vivid *ui, const char *name) {
    const VvTree *t = &panel(ui)->tree;
    unsigned i = 0;
    while (i < t->count && strcmp(t->items[i].name, name)) i++;
    CHECK(!named || i < t->count);
    if (i < t->count) vv_dev_panel_select(vv_dev(ui)->panels, t->items[i].name_id, false);
}

static void options(void) {
    for (size_t i = 1; i < vv_dev_option_count; ++i)
        CHECK(strcmp(vv_dev_options[i - 1].type, vv_dev_options[i].type) < 0);
    CHECK(vv_dev_options_find("VividPushButton") && !vv_dev_options_find("VividNothing") &&
        !vv_dev_options_find(NULL));

    unsigned turn = 0;
    Vivid *ui = vivid_create(&(VividApp){.view = marks}, &turn);
    CHECK(!vivid_dev_watching(ui));
    frame(ui);
    rest(ui);
    CHECK(vivid_dev_watching(ui));
    if (named)
        CHECK(given(ui, "save", "variant=light") && given(ui, "save", "size=sm") &&
            given(ui, "save", "color=red") && given(ui, "save", "full=true"));
    CHECK(given(ui, "plain", "color=#1971c2") == named && given(ui, "page", "record=42") &&
        !given(ui, "page", "record=41"));
    CHECK(!given(ui, "save", "icon=check") && !given(ui, "slider", "max=3.5"));
    vv_dev(ui)->panels->sidebar = VV_DEV_NODE;
    CHECK(vivid_devtools_select(ui, tools(), vivid_key("save")));
    rest(ui);
    const VvFacts *f = &panel(ui)->detail.options;
    if (named) CHECK(is(f, "variant", "light") && is(f, "icon", "check") && is(f, "label", "Save"));
    CHECK(!fact(f, "loading") && !fact(f, "action") && says(ui, "variant", true) == named);
    if (named) CHECK(says(ui, "Options", true));
    pick_component(ui, "ValueSlider");
    rest(ui);
    CHECK(is(f, "max", "3.5") == named && !fact(f, "value"));
    pick_component(ui, "PasswordInput");
    rest(ui);
    CHECK(is(f, "note", "Eight letters") == named && !fact(f, "value") && !says(ui, "hunter2000", true));
    snprintf(vv_dev(ui)->panels->filters[VV_DEV_ELEMENTS], 96, named ? "variant=light" : "record=50");
    turn = 8;
    ui->dirty = true;
    rest(ui);
    CHECK(!vivid_rect(ui, vv_dev_key(panel(ui), "none", 0), &(VividRect){0}) &&
        given(ui, "page", "record=50") && !says(ui, "No element matches", true));
    snprintf(vv_dev(ui)->panels->filters[VV_DEV_ELEMENTS], 96, "variant=lightest");
    ui->dirty = true;
    rest(ui);
    CHECK(says(ui, "No element matches", true));
    vivid_destroy(ui);
}

static void crowd(Vivid *ui, const void *data) {
    (void)data;
    vivid_dev_attribute(ui, 7000, "far", "away");
    vivid_dev_attribute(ui, 0, "no", "node");
    Column(.key = "many") {
        for (int i = 0; i < 300; ++i) VV_DEV_ATTRIBUTE(ui, parent, vivid_format(ui, "a%d", i), "%d", i);
        char long_text[400];
        memset(long_text, 'x', sizeof(long_text));
        memcpy(long_text + 99, "\xe2\x82\xac", 3);
        long_text[399] = 0;
        vivid_dev_attribute(ui, parent, NULL, "x");
        vivid_dev_attribute(ui, parent, "none", NULL);
        Column(.key = "long") vivid_dev_attribute(ui, parent, long_text, long_text);
    }
    DevTools(.key = "tools", .width = 620);
}

static void attributes(void) {
    Vivid *ui = vivid_create(&(VividApp){.view = crowd}, NULL);
    for (int i = 0; i < 5; ++i) { ui->dirty = true; frame(ui); }
    CHECK(vivid_devtools_select(ui, tools(), vivid_key("many")));
    rest(ui);
    CHECK(panel(ui)->notes.count == 101 && element(ui, "many")->option_count == 100 &&
        panel(ui)->detail.options.count == 80);
    CHECK(vivid_devtools_select(ui, tools(), vivid_key("long")));
    rest(ui);
    const VvFact *f = &panel(ui)->detail.options.items[0];
    CHECK(strlen(f->name) == 23 && strlen(f->value) == 99);
    vivid_destroy(ui);
}

static void nap(unsigned milliseconds) { vv_sleep(milliseconds); }

static void readback(void) {
    State s = {.secret = "hunter2000"};
    Vivid *ui = vivid_create(&app, &s);
    VividDevLogged logs[3];
    VividDevRequested requests[2];
    VividDevElement elements[64];
    frame(ui);
    CHECK(!vivid_dev_logs(ui, logs, 3) && !vivid_dev_requests(ui, requests, 2) && vivid_dev_rate(ui) <= 0);
    CHECK(vivid_dev_start(ui, (VividDevLimits){0}));
    for (int i = 0; i < 5; ++i) {
        char text[16];
        snprintf(text, sizeof(text), "Log %d", i);
        vivid_dev_log(ui, (VividDevLog){.level = VV_DEV_INFO, .message = text,
            .details = (VividDevPair[]){{"a", text}}, .detail_count = 1});
    }
    vivid_dev_log(ui, (VividDevLog){.level = VV_DEV_ERROR, .message = "Twice"});
    vivid_dev_log(ui, (VividDevLog){.level = VV_DEV_ERROR, .message = "Twice"});
    CHECK(vivid_dev_logs(ui, NULL, 0) == 6 && vivid_dev_logs(ui, logs, 3) == 6);
    CHECK(!strcmp(logs[0].log.message, "Twice") && logs[0].count == 2 && logs[0].log.level == VV_DEV_ERROR);
    CHECK(!strcmp(logs[1].log.message, "Log 4") && logs[1].log.detail_count == 1 &&
        !strcmp(logs[1].log.details[0].value, "Log 4"));
    const uint64_t first = vivid_dev_begin(ui, (VividDevRequest){.url = "https://example.com/a"});
    CHECK(vivid_dev_begin(ui, (VividDevRequest){.url = "https://example.com/b", .status = 404,
        .state = VV_DEV_FAILED, .duration = 0.5}));
    CHECK(vivid_dev_requests(ui, requests, 2) == 2 && requests[1].id == first &&
        requests[1].request.state == VV_DEV_PENDING);
    CHECK(!strcmp(requests[0].request.url, "https://example.com/b") && requests[0].request.status == 404 &&
        !strcmp(requests[0].request.method, "GET"));
    vivid_dev_clear(ui);
    CHECK(!strcmp(requests[0].request.url, "https://example.com/b") && !vivid_dev_logs(ui, logs, 3));

    const size_t count = vivid_dev_elements(ui, elements, 64);
    bool save = false;
    CHECK(count > 5 && count < 64 && !strcmp(elements[0].name, "Window") &&
        vivid_dev_elements(ui, elements, 1) == count);
    CHECK(vivid_dev_elements(ui, elements, 64) == count);
    for (size_t i = 1; i < count; ++i) {
        const VividDevElement *e = &elements[i];
        CHECK(e->parent < i && e->depth == elements[e->parent].depth + 1 && strcmp(e->text, "hunter2000"));
        save |= e->role == VV_BUTTON && e->key == vivid_key("save") && e->rect.w > 0 &&
            e->shown && e->focusable;
    }
    CHECK(save);
    for (int i = 0; i < 12; ++i) { ui->dirty = true; frame(ui); nap(4); }
    CHECK(vivid_dev_rate(ui) > 10 && vivid_dev_rate(ui) < 300);
    nap(130);
    CHECK(vivid_dev_rate(ui) <= 0);
    vivid_destroy(ui);
}
