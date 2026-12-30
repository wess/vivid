static void sample(Vivid *ui) {
    const VividDevPair headers[] = {{"Cookie", "id=7; theme=dark"}, {"Accept", "*/*"}}, back[] = {{"Set-Cookie", "seen=1; Path=/; Secure"}, {"Server", "edge"}};
    vivid_dev_begin(ui, (VividDevRequest){.url = "https://api.example/v1/items", .kind = VV_DEV_FETCH,
        .state = VV_DEV_FINISHED, .status = 200, .status_text = "OK", .transferred = 1000, .size = 4000,
        .sent = headers, .sent_count = 2, .received = back, .received_count = 2, .reply = "{\"items\": []}",
        .phases = {0.001, 0.002, 0.003, 0.004, 0.02, 0.01}, .source = VV_DEV_HERE});
    vivid_dev_begin(ui, (VividDevRequest){.url = "https://cdn.example/logo.png", .kind = VV_DEV_IMAGE,
        .state = VV_DEV_FAILED, .error = "Timed out"});
    vivid_dev_log(ui, (VividDevLog){.level = VV_DEV_WARNING, .message = "Slow reply",
        .details = (VividDevPair[]){{"after", "900 ms"}}, .detail_count = 1, .source = VV_DEV_HERE});
    vivid_dev_log(ui, (VividDevLog){.level = VV_DEV_ERROR, .message = "Timed out"});
    vivid_dev_log(ui, (VividDevLog){.message = "Ready"});
    vivid_dev_event(ui, (VividDevEvent){.band = VV_DEV_LAYOUT, .name = "Arrange", .start = 0.01,
        .duration = 0.002, .source = VV_DEV_HERE});
    const VividDevEntry entries[] = {{"theme", "dark", NULL}, {"size", "large", NULL}};
    vivid_dev_storage(ui, (VividDevStorage){.id = "cookies", .name = "Site cookies", .kind = VV_DEV_COOKIES,
        .entries = entries, .count = 1});
    vivid_dev_storage(ui, (VividDevStorage){.id = "settings", .name = "Settings",
        .entries = entries, .count = 2});
}

static void open_tab(Vivid *ui, VividDevTab tab) { vivid_devtools_tab(ui, tools(), tab); rest(ui); }

static void tabs_show(void) {
    State s = {.shown = true};
    Vivid *ui = vivid_create(&app, &s);
    frame(ui);
    open_tab(ui, VV_DEV_REQUESTS); CHECK(says(ui, "No network activity recorded", true));
    open_tab(ui, VV_DEV_STORAGE); CHECK(says(ui, "No storage was reported", true));
    open_tab(ui, VV_DEV_LOGS); CHECK(says(ui, "No messages", true));
    open_tab(ui, VV_DEV_TIMELINES);
    CHECK(says(ui, "No events recorded", true) && says(ui, "Start recording to measure", true));
    sample(ui);
    vivid_poll(ui, now);
    rest(ui);
    CHECK(says(ui, "Arrange", true));

    open_tab(ui, VV_DEV_LOGS);
    CHECK(says(ui, "Slow reply", true) && says(ui, "Ready", true) && !says(ui, "after:", true));
    VvPanel *p = vv_dev(ui)->panels;
    CHECK(vivid_focus_key(ui, vv_dev_key(p, "logs", 0)));
    key(ui, VV_HOME); key(ui, VV_ENTER);
    CHECK(says(ui, "after:", true) && says(ui, "900 ms", true));
    key(ui, VV_SPACE);
    CHECK(!says(ui, "after:", true));
    p->pills[VV_DEV_LOGS] = 1;
    ui->dirty = true;
    rest(ui);
    CHECK(says(ui, "Timed out", true) && !says(ui, "Slow reply", true) && !says(ui, "Ready", true));
    p->pills[VV_DEV_LOGS] = 0;
    snprintf(p->filters[VV_DEV_LOGS], sizeof(p->filters[0]), "900");
    ui->dirty = true;
    rest(ui);
    CHECK(says(ui, "Slow reply", true) && !says(ui, "Ready", true));
    press_part(ui, "Clear logs");
    CHECK(!vv_dev(ui)->logs.count && vv_dev(ui)->requests.count == 2 && says(ui, "No messages", true));

    open_tab(ui, VV_DEV_STORAGE);
    CHECK(says(ui, "Settings", true) && says(ui, "Site cookies", true) && says(ui, "large", true) &&
        p->chosen[VV_DEV_STORAGE] == vivid_key("settings"));
    CHECK(vivid_focus_key(ui, vv_dev_key(p, "domains", 0)));
    key(ui, VV_DOWN);
    CHECK(p->chosen[VV_DEV_STORAGE] == vivid_key("cookies") && !says(ui, "large", true));
    press_part(ui, "Clear all records");
    CHECK(!vv_dev(ui)->requests.count && vv_dev(ui)->domain_count == 2);

    open_tab(ui, VV_DEV_LAYERS);
    CHECK(says(ui, "Element", true) && p->order_count > 3);
    for (unsigned i = 1; i < p->order_count; ++i) {
        const VividRect a = p->tree.items[p->order[i - 1]].rect, b = p->tree.items[p->order[i]].rect;
        CHECK(a.w * a.h >= b.w * b.h);
    }
    s.many = 0;
    open_tab(ui, VV_DEV_AUDIT);
    CHECK(says(ui, "nodes checked", true));
    if (p->tree.finding_count) {
        const uint64_t want = p->tree.items[p->tree.findings[0].element].name_id;
        CHECK(vivid_focus_key(ui, vv_dev_key(p, "findings", 0)));
        key(ui, VV_HOME);
        CHECK(p->selected == want);
        key(ui, VV_ENTER);
        CHECK(p->tab == VV_DEV_ELEMENTS && p->selected == want);
    }
    vivid_destroy(ui);
}

static void lists(void) {
    State s = {.shown = true, .many = 5000};
    Vivid *ui = vivid_create(&app, &s);
    vivid_dev_start(ui, (VividDevLimits){.logs = 100000, .events = 100000, .bytes = 64 * 1024 * 1024});
    char text[32];
    for (int i = 0; i < 20000; ++i) {
        snprintf(text, sizeof(text), "Message %d", i);
        vivid_dev_log(ui, (VividDevLog){.message = text});
        vivid_dev_event(ui, (VividDevEvent){.name = text, .start = i * 0.001, .duration = 0.0005});
    }
    frame(ui);
    rest(ui);
    CHECK(panel(ui)->tree.count > 5000);
    for (unsigned t = 0; t < VV_DEV_TABS; ++t) {
        open_tab(ui, (VividDevTab)t);
        CHECK(ui->count - panel(ui)->elements < 1200);
    }
    open_tab(ui, VV_DEV_LOGS);
    CHECK(says(ui, "Message 19999", true) && !says(ui, "Message 100", true));
    open_tab(ui, VV_DEV_ELEMENTS);
    CHECK(vivid_focus_key(ui, vv_dev_key(panel(ui), "elements", 0)));
    key(ui, VV_END);
    CHECK(panel(ui)->selected == panel(ui)->tree.items[panel(ui)->tree.count - 1].name_id);
    vivid_destroy(ui);
}

static void newest(void) {
    State s = {.shown = true, .tab = VV_DEV_TIMELINES};
    Vivid *ui = vivid_create(&app, &s);
    vivid_dev_start(ui, (VividDevLimits){0});
    char text[32];
    for (int i = 0; i < 200; ++i) {
        snprintf(text, sizeof(text), "Event %d.", i);
        vivid_dev_event(ui, (VividDevEvent){.name = text, .start = i * 0.01, .duration = 0.001});
        if (i % 50 == 0) { vivid_poll(ui, now); rest(ui); }
    }
    vivid_poll(ui, now);
    rest(ui);
    CHECK(says(ui, "Event 199.", true));
    const VividRect list = part(ui, "events", 0);
    vivid_wheel(ui, list.x + 20, list.y + 20, 400);
    rest(ui);
    const VividListView before = vivid_virtuallist_view(ui,
        vivid_subkey(vv_dev_key(panel(ui), "events", 0), "view"));
    CHECK(before.first > 5 && !says(ui, "Event 199.", true));
    vivid_dev_event(ui, (VividDevEvent){.name = "Later", .start = 9});
    vivid_poll(ui, now);
    rest(ui);
    CHECK(vivid_virtuallist_view(ui, vivid_subkey(vv_dev_key(panel(ui), "events", 0), "view")).first ==
        before.first + 1);
    vivid_destroy(ui);
}

static void network(void) {
    State s = {.shown = true, .tab = VV_DEV_REQUESTS};
    Vivid *ui = vivid_create(&app, &s);
    vivid_dev_start(ui, (VividDevLimits){0});
    sample(ui);
    frame(ui);
    rest(ui);
    VvPanel *p = vv_dev(ui)->panels;
    CHECK(says(ui, "items", true) && says(ui, "logo.png", true) && says(ui, "Failed", true) &&
        says(ui, "2 requests", true));
    CHECK(vivid_focus_key(ui, vv_dev_key(p, "requests", 0)));
    key(ui, VV_DOWN);
    CHECK(p->chosen[VV_DEV_REQUESTS] && says(ui, "https://api.example/v1/items", true) &&
        says(ui, "200 OK", true));
    static const char *const words[] = {"Response headers", "seen", "2.9 KB (75%)",
        "40 ms", "{\"items\": []}"};
    for (unsigned i = 0; i < 5; ++i) {
        p->details = i;
        ui->dirty = true;
        rest(ui);
        CHECK(says(ui, words[i], true));
    }
    p->details = 1;
    ui->dirty = true;
    rest(ui);
    CHECK(says(ui, "theme", true) && says(ui, "dark", true) && !says(ui, "Secure", true));
    p->pills[VV_DEV_REQUESTS] = VV_DEV_IMAGE;
    ui->dirty = true;
    rest(ui);
    CHECK(says(ui, "logo.png", true) && says(ui, "1 request", true));
    press_part(ui, "Close details");
    CHECK(!p->chosen[VV_DEV_REQUESTS]);
    vivid_destroy(ui);
}

static void sources(void) {
    State s = {.shown = true, .tab = VV_DEV_SOURCES};
    Vivid *ui = vivid_create(&app, &s);
    frame(ui);
    rest(ui);
    CHECK(says(ui, "devtools.c", true) == named);
    if (named) {
        CHECK(says(ui, "Select a file", true));
        const char *file = element(ui, "words")->file;
        VividRect row = {0};
        CHECK(vivid_rect(ui, vivid_indexkey(vv_dev_key(panel(ui), "files", 0), vivid_key(file)), &row));
        click(ui, row.x + 30, row.y + 5);
        CHECK(panel(ui)->file.path && !strcmp(panel(ui)->file.path, file));
    }
    vivid_devtools_source(ui, tools(), (VividDevSource){"tests/kit/devtools.c", 3});
    rest(ui);
    CHECK(s.last.what == VV_DEV_SHOWN && !strcmp(s.file, "tests/kit/devtools.c") &&
        panel(ui)->file.count > 100);
    CHECK(says(ui, "Line 3", true) && says(ui, "src/kit/devtools/devtools.h", true));
    vivid_devtools_source(ui, tools(), (VividDevSource){"no/such/file.c", 9});
    rest(ui);
    CHECK(panel(ui)->file.error && says(ui, "be read", true));
    vivid_devtools_source(ui, tools(), (VividDevSource){NULL, 9});
    vivid_devtools_source(ui, tools(), (VividDevSource){"/dev/zero", 1});
    CHECK(panel(ui)->file.error);
    vivid_destroy(ui);
}
