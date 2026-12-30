static size_t found(const VividDevFinding *f, size_t count, const char *rule, const char *element_key) {
    size_t n = 0;
    for (size_t i = 0; i < count; ++i)
        n += !strcmp(f[i].rule, rule) && (!element_key || f[i].key == vivid_key(element_key));
    return n;
}

static bool quiet(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui;
    (void)e;
    (void)context;
    return false;
}

static void faulty(Vivid *ui, const void *data) {
    (void)data;
    Column(.width = VV_FILL, .padding = 20, .gap = 8, .align = VV_START, .fill = VV_COLOR(0xffffff)) {
        Text("Pale", .key = "pale", .ink = VV_COLOR(0xdddddd));
        Text("Weak", .key = "weak", .ink = VV_COLOR(0x858585));
        Text("Large", .key = "large", .ink = VV_COLOR(0x858585), .font_size = 30);
        Text("Fine", .key = "fine", .ink = VV_COLOR(0x222222));
        Row(.disabled = true) Text("Off", .key = "off", .ink = VV_COLOR(0xdddddd));
        Row(.key = "nameless", .focusable = true, .handler = quiet, .width = 40, .height = 40) {}
        Row(.gap = 2) {
            Row(.key = "tiny", .label = "Tiny", .focusable = true, .handler = quiet,
                .width = 16, .height = 16) {}
            Row(.key = "beside", .label = "Beside", .focusable = true, .handler = quiet,
                .width = 40, .height = 40) {}
        }
        Row(.pad = {30, 30, 30, 30}) Row(.key = "roomy", .label = "Roomy", .focusable = true,
            .handler = quiet, .width = 16, .height = 16) {}
        Row(.key = "twin", .label = "One", .focusable = true, .handler = quiet, .width = 40, .height = 40) {}
        Row(.key = "twin", .label = "Two", .focusable = true, .handler = quiet, .width = 40, .height = 40) {}
        Column(.key = "alone", .height = 50) Column() Column()
            Row(.key = "stray", .label = "Stray", .focusable = true, .handler = quiet, .width = 40,
                .height = 40, .tab_index = -1) {}
        Row(.key = "group", .label = "Group") {
            Row(.key = "first", .label = "First", .focusable = true, .handler = quiet,
                .width = 40, .height = 40) {}
            Row(.key = "second", .label = "Second", .focusable = true, .handler = quiet, .width = 40,
                .height = 40, .tab_index = -1) {}
        }
        Column(.key = "flat", .width = 100, .height = 0.0001f, .rigid = true) Column(.width = 20,
            .height = 20, .rigid = true) {}
        Row(.width = 100, .height = 30, .rigid = true) Row(.key = "wide", .width = 160,
            .height = 20, .rigid = true) {}
        Text("Too long for its box", .key = "cut", .width = 40, .rigid = true, .ink = VV_COLOR(0x111111));
        Text("Too long for its box", .key = "dots", .width = 40, .ellipsis = true, .ink = VV_COLOR(0x111111));
        Text("Small", .key = "small", .font_size = 8, .ink = VV_COLOR(0x111111));
        Scroll(.key = "scroll", .keep_scroll = true, .width = 200, .height = 40)
            for (int i = 0; i < 4; ++i)
                Row(.id = vivid_indexkey(9, (uint64_t)i), .label = "Below", .focusable = true,
                    .handler = quiet, .width = 40, .height = 40, .rigid = true) {}
    }
}

static void deep(Vivid *ui, const void *data) {
    (void)data;
    VividId at = VV_ROOT;
    for (int i = 0; i < 90; ++i) at = VV_NODE(ui, at, .width = 10, .height = 10);
}

static void audit(void) {
    Vivid *ui = vivid_create(&(VividApp){.title = "Faults", .view = faulty, .clear = VV_COLOR(0xffffff)},
        NULL);
    VividDevFinding f[64];
    CHECK(vivid_dev_audit(ui, f, 64) == 0);
    frame(ui);
    const size_t count = vivid_dev_audit(ui, f, 64);
    CHECK(count > 0 && count < 64);
    CHECK(found(f, count, "Text contrast", "pale") == 1 && found(f, count, "Text contrast", "weak") == 1);
    CHECK(!found(f, count, "Text contrast", "large") && !found(f, count, "Text contrast", "fine") &&
        !found(f, count, "Text contrast", "off"));
    CHECK(found(f, count, "Missing label", "nameless") == 1 && found(f, count, "Missing label", NULL) == 1);
    CHECK(found(f, count, "Small target", "tiny") == 1 && found(f, count, "Small target", NULL) == 1);
    CHECK(found(f, count, "Duplicate key", "twin") == 1 && found(f, count, "Duplicate key", NULL) == 1);
    CHECK(found(f, count, "Out of keyboard reach", "stray") == 1 &&
        found(f, count, "Out of keyboard reach", NULL) == 1);
    CHECK(found(f, count, "Collapsed box", NULL) == 0);
    CHECK(found(f, count, "Overflow", "wide") == 1);
    CHECK(found(f, count, "Cut text", "cut") == 1 && !found(f, count, "Cut text", "dots"));
    CHECK(found(f, count, "Small text", "small") == 1);
    for (size_t i = 1; i < count; ++i) CHECK(f[i - 1].severity >= f[i].severity);
    CHECK(f[0].rect.w > 0 && *f[0].message && *f[0].element);
    CHECK(vivid_dev_audit(ui, NULL, 0) == count && vivid_dev_audit(ui, f, 1) == count);
    CHECK(!vivid_dev_started(ui));
    vivid_destroy(ui);

    ui = vivid_create(&(VividApp){.title = "Deep", .view = deep}, NULL);
    frame(ui);
    CHECK(found(f, vivid_dev_audit(ui, f, 64), "Deep tree", NULL) == 1);
    vivid_destroy(ui);
}

static void covered(Vivid *ui, const void *data) {
    (void)data;
    static const uint8_t pixel[4] = {255, 255, 255, 255};
    Column(.width = VV_FILL, .padding = 20, .gap = 8, .align = VV_START, .fill = VV_COLOR(0xffffff)) {
        Overlay(.width = 200, .height = 30) {
            Column(.width = 200, .height = 30, .fill = VV_COLOR(0x000000)) {}
            Text("On black", .key = "onblack", .ink = VV_COLOR(0xffffff));
        }
        Row(.fill = VV_RGBA(0x000000, 0.5f)) Text("On a tint", .key = "ontint", .ink = VV_COLOR(0x000000));
        Row(.fill = VV_RGBA(0x000000, 0.8f)) Text("Hard", .key = "hard", .ink = VV_COLOR(0x000000));
        Overlay(.width = 60, .height = 30) {
            Image(.image = vivid_image(ui, 5, 1, 1, pixel, 4), .width = 60, .height = 30) {}
            Text("Photo", .key = "photo", .ink = VV_COLOR(0xffffff));
        }
        Column(.key = "none") Column(.width = 0, .height = 0) {}
    }
    Column(.layer = 5, .anchor = VV_AT_POINT, .x = 300, .y = 300) Text("Floats", .key = "floats",
        .ink = VV_COLOR(0xffffff));
    Column(.key = "zero", .width = 50, .height = 50) Column(.key = "gone", .max_height = 0.00001f,
        .width = 20, .rigid = true) Row(.width = 20, .height = 20, .rigid = true) {}
}

static void contrast(void) {
    Vivid *ui = vivid_create(&(VividApp){.title = "Fills", .view = covered, .clear = VV_COLOR(0xffffff)},
        NULL);
    VividDevFinding f[64];
    frame(ui);
    const size_t count = vivid_dev_audit(ui, f, 64);
    CHECK(!found(f, count, "Text contrast", "onblack") && !found(f, count, "Text contrast", "ontint") &&
        found(f, count, "Text contrast", "hard") == 1);
    CHECK(!found(f, count, "Text contrast", "photo") && !found(f, count, "Text contrast", "floats"));
    vivid_destroy(ui);
}

enum { MILD = 5000, GRAVE = 300 };
static void troubled(Vivid *ui, const void *data) {
    (void)data;
    Column(.width = 400, .align = VV_START, .fill = VV_COLOR(0xffffff)) {
        for (int i = 0; i < MILD; ++i)
            VV_NODE(ui, parent, .role = VV_LABEL, .text = "Mild", .font_size = 8, .ink = VV_COLOR(0x111111));
        for (int i = 0; i < GRAVE; ++i)
            VV_NODE(ui, parent, .id = vivid_indexkey(7, (uint64_t)i), .focusable = true, .handler = quiet,
                .width = 40, .height = 40);
    }
}

static void worst(void) {
    Vivid *ui = vivid_create(&(VividApp){.title = "Troubled", .view = troubled, .clear = VV_COLOR(0xffffff)},
        NULL);
    vivid_frame(ui, 1200, 80000, 1, now += 0.016);
    const size_t sizes[] = {1, 7, GRAVE, GRAVE + 1, 2000, 4096, MILD + GRAVE, 9000};
    for (size_t k = 0; k < sizeof(sizes) / sizeof(*sizes); ++k) {
        const size_t room = sizes[k];
        VividDevFinding *f = malloc((room + 1) * sizeof(*f));
        if (!f) continue;
        memset(f, 0xab, (room + 1) * sizeof(*f));
        const size_t all = vivid_dev_audit(ui, f, room), count = all < room ? all : room;
        CHECK(all == MILD + GRAVE);
        for (size_t i = 0; i < count; ++i) {
            CHECK(f[i].severity == (i < GRAVE ? VV_DEV_SEVERE : VV_DEV_CAUTION));
            CHECK(!strcmp(f[i].rule, i < GRAVE ? "Missing label" : "Small text") && *f[i].message);
            CHECK(!i || f[i].severity != f[i - 1].severity || f[i].rect.y > f[i - 1].rect.y);
        }
        CHECK(*(const unsigned char *)&f[count] == 0xab);
        free(f);
    }
    CHECK(vivid_dev_audit(ui, NULL, 50) == MILD + GRAVE);
    vivid_destroy(ui);
}

enum { CROWD = 400 };
static VividRect spread[CROWD];
static int depth[CROWD];
static void crowded_view(Vivid *ui, const void *data) {
    const unsigned *count = data;
    for (unsigned i = 0; i < *count; ++i)
        VV_NODE(ui, depth[i] ? VV_NODE(ui, VV_ROOT, .layer = depth[i], .anchor = VV_AT_POINT, .width = 1000,
            .height = 600, .rigid = true) : VV_ROOT, .id = vivid_indexkey(3, i), .label = "Spot",
            .focusable = true, .handler = quiet, .absolute = true, .rigid = true, .x = spread[i].x,
            .y = spread[i].y, .width = spread[i].w, .height = spread[i].h);
}

static bool tiny(VividRect r) { return r.w < 23.99f || r.h < 23.99f; }

static bool too_close(unsigned count, unsigned i) {
    const VividRect r = spread[i];
    const float x = r.x + r.w / 2, y = r.y + r.h / 2, reach = 11.99f;
    for (unsigned k = 0; k < count; ++k) {
        const VividRect o = spread[k];
        if (k == i || depth[k] != depth[i] || (o.x <= r.x && o.y <= r.y && o.x + o.w >= r.x + r.w &&
                o.y + o.h >= r.y + r.h)) continue;
        const float dx = fmaxf(fmaxf(o.x - x, x - o.x - o.w), 0),
            dy = fmaxf(fmaxf(o.y - y, y - o.y - o.h), 0);
        const float ox = o.x + o.w / 2 - x, oy = o.y + o.h / 2 - y;
        if (dx * dx + dy * dy < reach * reach || (tiny(o) && ox * ox + oy * oy < 4 * reach * reach))
            return true;
    }
    return false;
}

static void grid_view(Vivid *ui, const void *data) {
    const unsigned *count = data;
    const VividId page = VV_NODE(ui, VV_ROOT, .width = 4000, .height = 4000);
    for (unsigned i = 0; i < *count; ++i)
        VV_NODE(ui, page, .id = vivid_indexkey(4, i), .label = "Spot", .focusable = true, .handler = quiet,
            .absolute = true, .rigid = true, .x = (float)(i % 128) * 30, .y = (float)(i / 128) * 30,
            .width = 12, .height = 12);
}

static double audited(unsigned count) {
    Vivid *ui = vivid_create(&(VividApp){.title = "Grid", .view = grid_view}, &count);
    vivid_frame(ui, 4000, 4000, 1, now += 0.016);
    double best = INFINITY;
    for (int i = 0; i < 5; ++i) {
        const clock_t from = clock();
        CHECK(vivid_dev_audit(ui, NULL, 0) == 0);
        best = fmin(best, (double)(clock() - from) / CLOCKS_PER_SEC);
    }
    vivid_destroy(ui);
    return best;
}

static void crowds(void) {
    unsigned count = 0, close = 0, lone = 0;
    uint32_t seed = 7;
    Vivid *ui = vivid_create(&(VividApp){.title = "Crowd", .view = crowded_view, .clear = VV_COLOR(0xffffff)},
        &count);
    for (int round = 0; round < 40; ++round) {
        count = round < 4 ? (unsigned)round : 20 + (unsigned)round * 9;
        for (unsigned i = 0; i < count; ++i) {
            float at[4];
            for (int k = 0; k < 4; ++k) at[k] = (float)((seed = seed * 1664525 + 1013904223) >> 16 & 1023);
            const bool wide = i % 11 == 0;
            spread[i] = (VividRect){at[0] * 0.95f, round % 3 ? at[1] * 0.55f : 40,
                wide ? 200 + at[2] / 4 : 6 + at[2] / 40, wide ? 30 : 6 + at[3] / 40};
            if (i && i % 13 == 0) spread[i] = spread[i - 1];
            depth[i] = i % 7 == 3 ? 5 : 0;
        }
        frame(ui);
        for (unsigned i = 0; i < count; ++i) CHECK(vivid_rect(ui, vivid_indexkey(3, i), &spread[i]));
        VividDevFinding *f = calloc(CROWD * 4, sizeof(*f));
        const size_t all = f ? vivid_dev_audit(ui, f, CROWD * 4) : 0;
        for (unsigned i = 0; i < count; ++i) {
            const VividKey id = vivid_indexkey(3, i);
            bool told = false;
            for (size_t k = 0; k < all; ++k) told |= f[k].key == id && !strcmp(f[k].rule, "Small target");
            const bool want = tiny(spread[i]) && too_close(count, i);
            CHECK(told == want);
            close += want;
            lone += !want;
        }
        free(f);
    }
    CHECK(close > 100 && lone > 100);
    vivid_destroy(ui);
    const double some = audited(4000), many = audited(16000);
    if (many >= 9 * some + 0.002)
        fprintf(stderr, "audit: %.2f ms for 4000 controls, %.2f ms for 16000\n", some * 1e3, many * 1e3);
    CHECK(many < 9 * some + 0.002);
}
