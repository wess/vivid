enum { MANY = 200 };
static struct { atomic_uint asked, closed, done; unsigned char film[2000]; size_t bytes; } web;

static void *answer(size_t *bytes) {
    void *data = malloc(web.bytes);
    if (data) memcpy(data, web.film, *bytes = web.bytes);
    return data;
}

static void *held(const char *url, size_t *bytes, void *context) {
    atomic_fetch_add(&web.asked, 1);
    while (atomic_load(&web.closed) && (context || vivid_asset_wanted())) vv_sleep(1);
    void *data = strncmp(url, "pic:", 4) ? NULL : answer(bytes);
    atomic_fetch_add(&web.done, 1);
    return data;
}

static void loads(Vivid *ui, VividId parent, const State *s) {
    if (s->data) Picture(.key = "memory", .data = s->data, .bytes = s->bytes, .still = true);
    if (s->away) Column(.height = 3000, .rigid = true);
    if (s->url)
        Picture(.key = "web", .url = s->url, .height = 60, .aspect = 2, .loading = "cloud",
            .still = true) Label("Instead", .key = "webinstead");
    if (s->url) Picture(.key = "free", .url = s->url, .still = true);
    if (s->path) Picture(.key = "disk", .file = s->path);
    if (s->path) Avatar("Ada Lovelace", .key = "face", .file = s->path);
    for (unsigned i = 0; i < s->many; ++i)
        Picture(.id = vivid_indexkey(77, i), .url = vivid_format(ui, "pic:%u", i), .width = 10, .height = 10);
}

static const VividNode *seen(const Vivid *ui, const char *key) {
    return &ui->nodes[vv_lookup(ui, vivid_key(key))].desc;
}

static void check_slow(Vivid *ui, State *s) {
    s->url = "pic:one";
    frame(ui);
    CHECK(!ui->loading && rect_of(ui, "webinstead").w > 0 && idle(ui));
    atomic_store(&web.closed, 1);
    vivid_fetcher(ui, held, NULL);
    frame(ui);
    CHECK(ui->loading == 2 && rect_of(ui, "webinstead").w < 0);
    NEAR(rect_of(ui, "web").w, 120); NEAR(rect_of(ui, "web").h, 60); NEAR(rect_of(ui, "free").h, 0);
    CHECK(seen(ui, "web")->fill.a == 0 && !vivid_changed(ui) && vivid_deadline(ui) > now + 0.19 &&
        vivid_deadline(ui) < now + 0.21);
    vivid_frame(ui, 420, 1500, 1, now += 0.19);
    CHECK(seen(ui, "web")->fill.a == 0);
    vivid_frame(ui, 420, 1500, 1, now = vivid_deadline(ui));
    CHECK(seen(ui, "web")->fill.a > 0 && !vivid_changed(ui) && vivid_deadline(ui) > now + 0.02);
    NEAR(rect_of(ui, "web").w, 120); NEAR(rect_of(ui, "free").w, 120);
    s->away = true;
    CHECK(idle(ui) && ui->loading == 2);
    s->away = false;
    ui->hub->reduced_motion = true;
    CHECK(idle(ui) && ui->loading == 2);
    ui->hub->reduced_motion = false;
    atomic_store(&web.closed, 0);
    CHECK(ready(ui) && shown(ui, "web") == 1 && idle(ui));
    CHECK(atomic_load(&web.asked) == 1);
    NEAR(rect_of(ui, "web").w, 120); NEAR(rect_of(ui, "free").w, 12);
}

static void asked(unsigned times) {
    for (unsigned i = 0; i < 5000 && atomic_load(&web.asked) < times; ++i) vv_sleep(1);
    CHECK(atomic_load(&web.asked) == times);
}

static void check_failure(Vivid *ui, State *s) {
    atomic_store(&web.asked, 0);
    s->url = "gone";
    CHECK(ready(ui) && rect_of(ui, "webinstead").w > 0 && idle(ui) && atomic_load(&web.asked) == 1);
    char name[] = "pic:two";
    atomic_store(&web.closed, 1);
    s->url = name;
    frame(ui);
    asked(2);
    memset(name, 'x', sizeof(name) - 1);
    s->url = NULL;
    frame(ui);
    CHECK(!ui->loading && idle(ui));
    static int stubborn;
    vivid_fetcher(ui, held, &stubborn);
    s->url = "pic:three";
    frame(ui);
    asked(3);
    s->url = NULL;
    frame(ui);
    atomic_store(&web.closed, 0);
    for (unsigned i = 0; i < 5000 && atomic_load(&web.done) < 4; ++i) vv_sleep(1);
    CHECK(atomic_load(&web.done) == 4 && idle(ui) &&
        !vivid_image(ui, vivid_subkey(vivid_subkey(vivid_key("pic:three"), "url"), "picture"), 0, 0, NULL,
        0).index);
    vivid_fetcher(ui, held, NULL);
}

static unsigned images(Vivid *ui) {
    unsigned n = 0;
    for (unsigned i = 0; i < MANY; ++i) {
        const VividId id = vv_lookup(ui, vivid_indexkey(77, i));
        n += id && ui->nodes[id].desc.image.index;
    }
    return n;
}

static void squeeze(Vivid *ui) {
    const size_t other = 200u * 1024 * 1024;
    CHECK(idle(ui));
    ui->hub->picture_bytes += other;
    vv_images_trim(ui->hub);
    ui->hub->picture_bytes -= other;
}

static void check_many(Vivid *ui, State *s) {
    VvHub *hub = ui->hub;
    web.bytes = gif(web.film, 12, 1, 1);
    atomic_store(&web.asked, 0);
    s->many = MANY;
    CHECK(ready(ui) && images(ui) == MANY && atomic_load(&web.asked) == MANY && idle(ui));
    s->many = 0;
    const unsigned before = hub->picture_count;
    squeeze(ui);
    s->many = MANY;
    frame(ui);
    CHECK(ui->loading > 0);
    CHECK(ready(ui) && images(ui) == MANY && atomic_load(&web.asked) == MANY * 2 &&
        hub->picture_count <= before + 1);
    CHECK(vivid_image_drop(ui, vivid_subkey(vivid_subkey(vivid_key("pic:7"), "url"), "loaded")));
    CHECK(ready(ui) && images(ui) == MANY && atomic_load(&web.asked) == MANY * 2 + 1);
    s->many = 0;
}

static void check_files(Vivid *ui, State *s, const char *path) {
    FILE *file = fopen(path, "wb");
    CHECK(file && fwrite(web.film, 1, web.bytes, file) == web.bytes);
    if (file) fclose(file);
    char name[600];
    snprintf(name, sizeof(name), "%s", path);
    s->path = name;
    frame(ui);
    CHECK(shows(ui, "\"AL\""));
    CHECK(ready(ui) && shown(ui, "disk") == 1 && shown(ui, "face") == 1 && !shows(ui, "\"AL\""));
    NEAR(rect_of(ui, "disk").w, 12);
    s->path = NULL;
    frame(ui);
    CHECK(vivid_image_size(ui, vivid_picture_file(ui, path)).w == 12);
    vivid_image_drop(ui, vivid_subkey(vivid_key(path), "loaded"));
    vivid_image_drop(ui, vivid_subkey(vivid_key(path), "picture"));
    file = fopen(path, "wb");
    if (file) { fputs(drawing, file); fclose(file); }
    s->path = name;
    CHECK(ready(ui) && seen(ui, "disk")->image.index && seen(ui, "face")->image.index && idle(ui));
    NEAR(rect_of(ui, "disk").w, 200); NEAR(rect_of(ui, "disk").h, 100);
    s->path = "/no/such/picture.png";
    CHECK(ready(ui) && shows(ui, "\"AL\"") && !seen(ui, "disk")->image.index);
    s->path = NULL;
}

#ifdef __APPLE__
static size_t photo(unsigned char *to) {
    static const uint16_t entries[][2] = {{0x100, 4}, {0x101, 2}, {0x102, 8}, {0x103, 1}, {0x106, 1},
        {0x111, 0}, {0x112, 6}, {0x115, 1}, {0x116, 2}, {0x117, 8}};
    enum { COUNT = sizeof(entries) / sizeof(*entries), PIXELS = 10 + COUNT * 12 + 4 };
    memset(to, 0, PIXELS);
    memcpy(to, "II*\0\10\0\0\0", 8);
    to[8] = COUNT;
    for (unsigned i = 0; i < COUNT; ++i) {
        unsigned char *e = to + 10 + i * 12;
        const unsigned value = entries[i][0] == 0x111 ? PIXELS : entries[i][1];
        e[0] = (unsigned char)entries[i][0]; e[1] = 1; e[2] = 3; e[4] = 1; e[8] = (unsigned char)value;
    }
    for (unsigned i = 0; i < 8; ++i) to[PIXELS + i] = (unsigned char)(i * 30);
    return PIXELS + 8;
}
#endif

/* Under a sanitizer this shows whether a thread still reads it. */
static void check_memory(Vivid *ui, State *s) {
    enum { SIZE = 1 << 20 };
    for (unsigned i = 0; i < 60; ++i) {
        unsigned char *data = calloc(1, SIZE);
        CHECK(data);
        if (!data) return;
        memcpy(data, web.film, web.bytes);
        s->data = data;
        s->bytes = SIZE - i;
        frame(ui);
        CHECK(ui->loading == 1 || seen(ui, "memory")->image.index);
        s->data = NULL;
        if (i % 2) frame(ui);
        free(data);
        frame(ui);
        CHECK(!ui->loading);
    }
    s->data = web.film;
    s->bytes = web.bytes;
    CHECK(ready(ui) && shown(ui, "memory") == 1 && idle(ui));
    s->data = NULL;
    squeeze(ui);
    s->data = web.film;
    frame(ui);
    CHECK(ui->loading == 1);
    CHECK(ready(ui) && shown(ui, "memory") == 1);
#ifdef __APPLE__
    static unsigned char sideways[256];
    s->bytes = photo(sideways);
    s->data = sideways;
    CHECK(ready(ui) && seen(ui, "memory")->image.index);
    NEAR(rect_of(ui, "memory").w, 2);
    NEAR(rect_of(ui, "memory").h, 4);
#endif
    s->data = NULL;
}

static void check_loads(Vivid *ui, State *s, const char *path) {
    web.bytes = gif(web.film, 12, 3, 1);
    s->data = NULL;
    check_slow(ui, s);
    check_failure(ui, s);
    check_many(ui, s);
    check_files(ui, s, path);
    check_memory(ui, s);
    squeeze(ui);
    atomic_store(&web.closed, 1);
    s->many = MANY;
    frame(ui);
    CHECK(ui->loading == MANY);
}
