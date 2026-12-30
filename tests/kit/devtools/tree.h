static void reader(void) {
    State s = {.shown = true};
    Vivid *ui = vivid_create(&app, &s);
    frame(ui);
    rest(ui);
    const VvTree *t = &panel(ui)->tree;
    CHECK(t->count > 8 && !strcmp(t->items[0].name, "Window") && t->items[0].end == t->count);
    CHECK(!element(ui, "tools"));
    for (unsigned i = 1; i < t->count; ++i) {
        const VvElement *e = &t->items[i];
        CHECK(e->parent < i && e->end > i && e->end <= t->items[e->parent].end &&
            e->depth == t->items[e->parent].depth + 1);
        CHECK(vv_dev_tree_find(t, e->name_id) == i);
    }
    const VvElement *root = element(ui, "root"), *words = element(ui, "words");
    CHECK(root && words && !strcmp(root->name, "Row") && !strcmp(words->name, "Text"));
    CHECK(words && !strcmp(vv_dev_tree_text(t, words->words), "Quiet words") &&
        !strcmp(vv_dev_tree_text(t, words->key_text), "words"));
    if (named) CHECK(words && words->file && strstr(words->file, "devtools.c") && words->line > 0);
    else CHECK(words && !words->file && !words->line);
    bool button = false, input = false;
    for (unsigned i = 0; i < t->count; ++i) {
        button |= t->items[i].marked && !strcmp(t->items[i].name, "PushButton");
        input |= t->items[i].marked && !strcmp(t->items[i].name, "TextInput");
    }
    CHECK(button == named && input == named);
    CHECK(!panel(ui)->lit.element);

    const uint64_t id = words ? words->name_id : 0;
    const unsigned before = panel(ui)->elements;
    CHECK(vivid_devtools_select(ui, tools(), vivid_key("words")));
    s.extra = true;
    ui->dirty = true;
    rest(ui);
    CHECK(panel(ui)->elements == before + 1 && panel(ui)->selected == id &&
        element(ui, "words")->name_id == id);
    VividDevView v;
    CHECK(vivid_devtools_view(ui, tools(), &v) && v.selected && v.key == vivid_key("words") &&
        v.elements == before + 1);
    s.empty = true;
    ui->dirty = true;
    rest(ui);
    CHECK(vivid_devtools_view(ui, tools(), &v) && !v.selected && says(ui, "The element is gone", true));
    vivid_destroy(ui);
}

/* What a text field holds must not show up anywhere in the inspector. */
static void secrets(void) {
    State s = {.shown = true, .name = "Ada Lovelace", .secret = "hunter2000"};
    Vivid *ui = vivid_create(&app, &s);
    frame(ui);
    rest(ui);
    for (unsigned shown = 0; shown < 2; ++shown) {
        const VvTree *t = &panel(ui)->tree;
        for (size_t i = 0; i < t->used; ++i) {
            CHECK(strncmp(t->text + i, "hunter2000", 10) && strncmp(t->text + i, "Ada Love", 8));
        }
        for (unsigned side = 0; side < VV_DEV_SIDEBARS; ++side) {
            CHECK(vivid_devtools_select(ui, tools(), vivid_key("password")));
            vv_dev(ui)->panels->sidebar = (VividDevSidebar)side;
            ui->dirty = true;
            rest(ui);
            CHECK(!says(ui, "hunter2000", true));
        }
        if (shown) break;
        VividId eye = 0;
        for (VividId id = 1; id <= ui->count; ++id)
            if (ui->nodes[id].desc.label && !strcmp(ui->nodes[id].desc.label, "Show text")) eye = id;
        CHECK(eye);
        if (eye) click(ui, ui->nodes[eye].rect.x + 4, ui->nodes[eye].rect.y + 4);
        const VividId field = vv_lookup(ui, vivid_key("password"));
        CHECK(field && ui->nodes[field].desc.editor && !vv_editor_masked(ui->nodes[field].desc.editor));
    }
    vivid_destroy(ui);
}

static const VvFact *fact(const VvFacts *f, const char *name) {
    for (unsigned i = 0; i < f->count; ++i) if (!strcmp(f->items[i].name, name)) return &f->items[i];
    return NULL;
}

static bool is(const VvFacts *f, const char *name, const char *value) {
    const VvFact *found = fact(f, name);
    if (!found || strcmp(found->value, value))
        fprintf(stderr, "%s is %s, not %s\n", name, found ? found->value : "missing", value);
    return found && !strcmp(found->value, value);
}

static void details(void) {
    VvFacts f = {0};
    vv_dev_styles_read(&f, &(VividNode){.flow = VV_ROW, .width = VV_FILL, .height = VV_FLEX(2),
        .padding = 8.5f, .margin = {1, 2, 1, 2}, .pad = {1, 2, 3, 4}, .fill = VV_COLOR(0x1971c2),
        .ink = VV_RGBA(0xffffff, 0.5f), .align = VV_CENTER, .justify = VV_BETWEEN, .hidden = true, .x = NAN,
        .cursor = VV_CURSOR_POINTER, .shift = {1, 2}, .weight = 600});
    CHECK(is(&f, "flow", "row") && is(&f, "width", "fill") && is(&f, "height", "flex(2)") &&
        is(&f, "padding", "8.5"));
    CHECK(is(&f, "margin", "1 2") && is(&f, "pad", "1 2 3 4") && is(&f, "fill", "#1971c2") &&
        is(&f, "ink", "#ffffff80"));
    CHECK(is(&f, "align", "center") && is(&f, "justify", "between") && is(&f, "hidden", "true") &&
        is(&f, "cursor", "pointer"));
    CHECK(is(&f, "shift", "1 2") && is(&f, "weight", "600") && fact(&f, "fill")->swatch &&
        !fact(&f, "gap") && !fact(&f, "clip"));
    VvFacts wrong = {0};
    vv_dev_styles_read(&wrong, &(VividNode){.align = (VividAlign)77, .cursor = (VividCursor)-3,
        .fit = (VividFit)9, .margin = {VV_PUSH, 0, 0, VV_PUSH}});
    CHECK(!fact(&wrong, "align") && !fact(&wrong, "cursor") && !fact(&wrong, "fit") &&
        is(&wrong, "margin", "push 0 0 push"));
    for (int i = 0; i < 200; ++i) vv_dev_fact(&wrong, "x", "%0200d", i);
    CHECK(wrong.count == 80 && strlen(wrong.items[79].value) < sizeof(wrong.items[79].value));
}
