static const VividApp app = {.title = "Sample", .view = view, .update = update, .clear = {1, 1, 1, 1}};

static const VividDevLog *log_at(Vivid *ui, unsigned i) {
    return &((const VvLogRecord *)(const void *)vv_dev_ring_at(&vv_dev(ui)->logs, i))->log;
}

static void store(void) {
    State s = {0};
    Vivid *ui = vivid_create(&app, &s);
    frame(ui);
    vivid_dev_log(ui, (VividDevLog){.message = "Lost"});
    CHECK(vivid_dev_begin(ui, (VividDevRequest){.url = "https://a.example/x"}) == 0);
    vivid_dev_storage(ui, (VividDevStorage){.id = "a"});
    vivid_dev_event(ui, (VividDevEvent){.name = "e"});
    vivid_dev_clear(ui);
    CHECK(!vivid_dev_started(ui) && vivid_dev_time(ui) == 0 && !vv_dev(ui));
    CHECK(vivid_dev_start(ui, (VividDevLimits){.logs = 5, .requests = 3, .events = 4, .bytes = 64 * 1024}));
    CHECK(vivid_dev_started(ui) && vivid_dev_start(ui, (VividDevLimits){0}));
    VvDev *dev = vv_dev(ui);

    for (int i = 0; i < 3; ++i) vivid_dev_log(ui, (VividDevLog){.level = VV_DEV_WARNING, .message = "Again"});
    CHECK(dev->logs.count == 1 && ((const VvLogRecord *)(const void *)vv_dev_ring_at(&dev->logs, 0))->count ==
        3);
    for (int i = 0; i < 9; ++i) {
        char text[16];
        snprintf(text, sizeof(text), "Line %d", i);
        vivid_dev_log(ui, (VividDevLog){.message = text});
    }
    CHECK(dev->logs.count == 5 && !strcmp(log_at(ui, 0)->message, "Line 4") &&
        !strcmp(log_at(ui, 4)->message, "Line 8"));
    CHECK(!vv_dev_ring_find(&dev->logs, 1, NULL));
    vivid_dev_log(ui, (VividDevLog){.level = (VividDevLevel)99, .details = (VividDevPair[]){{NULL, NULL}},
        .detail_count = 1});
    CHECK(log_at(ui, 4)->level == VV_DEV_LOG && !*log_at(ui, 4)->message && !*log_at(ui, 4)->details[0].name);

    char *huge = malloc(200001);
    for (int i = 0; i < 100000; ++i) memcpy(huge + i * 2, "\xc3\xa9", 2);
    huge[200000] = 0;
    for (int i = 0; i < 12; ++i)
        vivid_dev_log(ui, (VividDevLog){.level = (VividDevLevel)(i % 5), .message = huge + (i % 2) * 2});
    CHECK(dev->logs.bytes <= dev->logs.room && dev->logs.count >= 1 && dev->logs.count < 5);
    const char *cut = log_at(ui, 0)->message;
    CHECK(strlen(cut) < 17000 && !strcmp(cut + strlen(cut) - 3, "\xe2\x80\xa6") &&
        (unsigned char)cut[strlen(cut) - 4] == 0xa9);

    const uint64_t id = vivid_dev_begin(ui, (VividDevRequest){.url = "https://api.example/v1/items?page=2",
        .kind = VV_DEV_FETCH});
    CHECK(id && dev->requests.count == 1);
    vivid_dev_finish(ui, id, (VividDevRequest){.status = 404, .transferred = 10, .phases = {0.001,
        0, 0, 0, 0.004, NAN}});
    const VividDevRequest *r = &((const VvRequestRecord *)(const void *)vv_dev_ring_find(&dev->requests, id,
        NULL))->request;
    CHECK(r->state == VV_DEV_FINISHED && r->status == 404 && r->kind == VV_DEV_FETCH &&
        !strcmp(r->method, "GET"));
    CHECK(fabs(r->duration - 0.005) < 1e-9 && vv_dev_request_failed(r));
    CHECK(dev->events.count == 1);
    for (int i = 0; i < 4; ++i) vivid_dev_begin(ui, (VividDevRequest){.url = "x", .state = VV_DEV_FAILED});
    CHECK(dev->requests.count == 3 && dev->events.count == 4);
    vivid_dev_finish(ui, id, (VividDevRequest){.status = 200});
    vivid_dev_finish(ui, 0, (VividDevRequest){0});
    CHECK(dev->requests.count == 3 && !vv_dev_ring_find(&dev->requests, id, NULL));
    CHECK(vivid_dev_begin(ui, (VividDevRequest){.url = huge, .body = huge, .reply = huge}) == 0);

    const char *const columns[] = {"Path"}, *const extra[] = {"/"};
    VividDevEntry entries[] = {{"a", "1", extra}, {"b", "2", NULL}};
    vivid_dev_storage(ui, (VividDevStorage){.id = "settings", .columns = columns, .column_count = 1,
        .entries = entries, .count = 2});
    vivid_dev_storage(ui, (VividDevStorage){.id = "settings", .name = "Settings",
        .entries = entries, .count = 1});
    vivid_dev_storage(ui, (VividDevStorage){.id = "", .entries = entries, .count = 1});
    CHECK(dev->domain_count == 1 && dev->domains[0]->storage.count == 1 &&
        !strcmp(dev->domains[0]->storage.name, "Settings"));
    VividDevEntry *many = calloc(100000, sizeof(*many));
    for (int i = 0; i < 100000; ++i) many[i] = (VividDevEntry){"key", "value", NULL};
    vivid_dev_storage(ui, (VividDevStorage){.id = "large", .entries = many, .count = 100000});
    CHECK(dev->domain_count == 2 && dev->domain_bytes <= dev->domain_room);
    CHECK(dev->domains[1]->total == 100000 && dev->domains[1]->storage.count > 100 &&
        dev->domains[1]->storage.count < 100000);
    vivid_dev_storage_remove(ui, "large");
    vivid_dev_storage_remove(ui, "nothing");
    CHECK(dev->domain_count == 1 && dev->domain_bytes == dev->domains[0]->head.bytes);

    VV_DEV_MEASURE(ui, VV_DEV_WORK, "Sum") s.many = 3;
    const VividDevEvent *e = &((const VvEventRecord *)(const void *)vv_dev_ring_at(&dev->events,
        dev->events.count - 1))->event;
    CHECK(s.many == 3 && !strcmp(e->name, "Sum") && e->duration >= 0 && e->source.line > 0);
    vivid_dev_event(ui, (VividDevEvent){.start = NAN, .duration = INFINITY, .band = (VividDevBand)50});
    vivid_dev_clear(ui);
    CHECK(!dev->logs.count && !dev->requests.count && !dev->events.count && !dev->logs.bytes &&
        dev->domain_count == 1);
    free(many);
    free(huge);
    vivid_destroy(ui);
}

static double reported(Vivid *ui, const VividDevEntry *entries, size_t count) {
    double best = INFINITY;
    for (int i = 0; i < 5; ++i) {
        const clock_t from = clock();
        for (int k = 0; k < 4; ++k)
            vivid_dev_storage(ui, (VividDevStorage){.id = "large", .entries = entries, .count = count});
        best = fmin(best, (double)(clock() - from) / CLOCKS_PER_SEC);
    }
    return best;
}

static void domains(void) {
    enum { MANY = 100000, SIZE = 1000 };
    State s = {0};
    Vivid *ui = vivid_create(&app, &s);
    CHECK(vivid_dev_start(ui, (VividDevLimits){.bytes = 8 * 1024 * 1024}));
    VvDev *dev = vv_dev(ui);
    char id[400];
    for (size_t length = 250; length < 270; ++length) {
        memset(id, 'i', sizeof(id));
        memcpy(id + length - 2, "\xc3\xa9", 2);
        id[length] = 0;
        for (int i = 0; i < 70; ++i)
            vivid_dev_storage(ui, (VividDevStorage){.id = id,
                .entries = &(VividDevEntry){"a", "b", NULL}, .count = 1});
        CHECK(dev->domain_count == 1);
        vivid_dev_storage_remove(ui, id);
        CHECK(dev->domain_count == 0 && dev->domain_bytes == 0);
    }
    VividDevEntry *entries = calloc(MANY, sizeof(*entries));
    char *text = malloc(SIZE + 1);
    if (entries && text) {
        memset(text, 'v', SIZE);
        text[SIZE] = 0;
        const char *const extra[] = {"extra"};
        for (int i = 0; i < MANY; ++i) entries[i] = (VividDevEntry){"key", text, i % 3 ? NULL : extra};
        const char *const columns[] = {"Column"};
        vivid_dev_storage(ui, (VividDevStorage){.id = "small", .entries = entries, .count = 9});
        const size_t before = dev->domain_bytes;
        vivid_dev_storage(ui, (VividDevStorage){.id = "large", .columns = columns, .column_count = 1,
            .entries = entries, .count = MANY});
        const VvStorageRecord *r = dev->domains[1];
        CHECK(dev->domain_count == 2 && r->total == MANY && r->head.bytes <= dev->domain_room - before);
        CHECK(r->head.bytes + SIZE + 200 > dev->domain_room - before && r->storage.count > 100 &&
            r->storage.count < MANY);
        CHECK(r->size == r->storage.count * (SIZE + 3) &&
            !strcmp(r->storage.entries[r->storage.count - 1].value, text));
        CHECK(!strcmp(r->storage.entries[0].extra[0], "extra") && !r->storage.entries[1].extra);
        const double some = reported(ui, entries, MANY / 8), many = reported(ui, entries, MANY);
        if (many >= 3 * some + 0.002)
            fprintf(stderr, "storage: %.2f ms for %d entries, %.2f ms for %d\n", some * 250,
                MANY / 8, many * 250, MANY);
        CHECK(many < 3 * some + 0.002);
    }
    free(text);
    free(entries);
    vivid_destroy(ui);
}

typedef struct { Vivid *ui; int id; } Work;
static VV_THREAD report(void *data) {
    const Work *w = data;
    char text[32];
    for (int i = 0; i < 2000; ++i) {
        snprintf(text, sizeof(text), "%d from %d", i, w->id);
        vivid_dev_log(w->ui, (VividDevLog){.message = text, .details = (VividDevPair[]){{"i", text}},
            .detail_count = 1});
        const uint64_t id = vivid_dev_begin(w->ui, (VividDevRequest){.url = "https://a.example/thread"});
        vivid_dev_finish(w->ui, id, (VividDevRequest){.status = 200});
    }
    return VV_THREAD_END;
}

static void threads(void) {
    State s = {.shown = true, .tab = VV_DEV_LOGS};
    Vivid *ui = vivid_create(&app, &s);
    CHECK(vivid_dev_start(ui, (VividDevLimits){.logs = 300, .requests = 200}));
    frame(ui);
    enum { COUNT = 6 };
    Work work[COUNT];
    VvThread handles[COUNT];
    for (int i = 0; i < COUNT; ++i) {
        work[i] = (Work){ui, i};
        CHECK(vv_thread(&handles[i], report, &work[i]));
    }
    for (int i = 0; i < 60; ++i) {
        vivid_devtools_tab(ui, tools(), i % 2 ? VV_DEV_LOGS : VV_DEV_REQUESTS);
        vivid_poll(ui, now);
        frame(ui);
    }
    for (int i = 0; i < COUNT; ++i) vv_join(handles[i]);
    VvDev *dev = vv_dev(ui);
    CHECK(dev->logs.count == 300 && dev->requests.count == 200);
    for (unsigned i = 1; i < dev->logs.count; ++i)
        CHECK(vv_dev_ring_at(&dev->logs, i)->id > vv_dev_ring_at(&dev->logs, i - 1)->id);
    rest(ui);
    CHECK(!vivid_changed(ui));
    vivid_dev_log(ui, (VividDevLog){.message = "After"});
    CHECK(vivid_poll(ui, now));
    rest(ui);
    CHECK(!vivid_changed(ui));
    vivid_destroy(ui);
}

static void formats(void) {
    State s = {0};
    Vivid *ui = vivid_create(&app, &s);
    frame(ui);
    CHECK(!strcmp(vv_dev_bytes(ui, 512), "512 B") && !strcmp(vv_dev_bytes(ui, 2048), "2.0 KB") &&
        !strcmp(vv_dev_bytes(ui, 5242880), "5.00 MB"));
    CHECK(!strcmp(vv_dev_seconds(ui, 0.00025), "0.25 ms") && !strcmp(vv_dev_seconds(ui, 0.042), "42 ms") &&
        !strcmp(vv_dev_seconds(ui, 1.5), "1.50 s"));
    CHECK(!strcmp(vv_dev_clock(ui, 83.4567), "01:23.456") && !strcmp(vv_dev_clock(ui, -1), "00:00.000"));
    CHECK(!strcmp(vv_dev_count(ui, 1, "row", "rows"), "1 row") &&
        !strcmp(vv_dev_count(ui, 1234567, "row", "rows"), "1,234,567 rows"));
    CHECK(!strcmp(vv_dev_elide(ui, "abcdefghij", 5), "ab\xe2\x80\xa6ij") &&
        !strcmp(vv_dev_elide(ui, "abc", 5), "abc"));
    CHECK(!strcmp(vv_dev_request_name(ui, "https://a.example/v1/items?x=1"), "items") &&
        !strcmp(vv_dev_request_name(ui, "https://a.example/"), "a.example"));
    CHECK(!strcmp(vv_dev_request_domain(ui, "https://me:pw@a.example:80/x"), "a.example:80") &&
        !*vv_dev_request_domain(ui, "x/y"));
    CHECK(!strcmp(vv_dev_request_name(ui, ""), "/") && vv_dev_has("Hello", "ELL") &&
        !vv_dev_has("Hello", "elo") && !vv_dev_has(NULL, "a"));
    vivid_destroy(ui);
}
