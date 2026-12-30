static void readable(void) {
    State s = {.shown = true};
    VividThemes *all = vivid_themes(true);
    for (size_t t = 0; t < vivid_themes_count(all); ++t) {
        const VividTheme *theme = vivid_themes_at(all, t);
        Vivid *ui = vivid_create(&app, &s);
        CHECK(vivid_theme_use(ui, theme, theme));
        frame(ui);
        const VvInk *ink = &panel(ui)->ink;
        const VividColor words[] = {ink->text, ink->dim, ink->accent, ink->tag, ink->attribute, ink->value,
            ink->property, ink->success, ink->warning, ink->danger, ink->info};
        for (unsigned i = 0; i < sizeof(words) / sizeof(*words); ++i)
            CHECK(vivid_contrast(words[i], ink->chrome) >= 4.5f &&
                vivid_contrast(words[i], ink->content) >= 4.5f);
        CHECK(vivid_contrast(ink->on_selected, ink->selected) >= 4.5f);
        vivid_destroy(ui);
    }
    vivid_themes_free(all);
}

static void inspector(void) {
    State s = {.shown = true};
    Vivid *ui = vivid_create(&app, &s);
    frame(ui);
    rest(ui);
    VividDevView v;
    CHECK(vivid_devtools_view(ui, tools(), &v) && v.tab == VV_DEV_ELEMENTS && !v.drawer && !v.picking &&
        !v.recording && v.selected);
    CHECK(!vivid_devtools_view(ui, vivid_key("other"), &v) && !vivid_devtools_view(ui, 0, &v));
    CHECK(says(ui, "Elements", true) && says(ui, "Audit", true));

    press_part(ui, "Dock to bottom");
    CHECK(s.last.what == VV_DEV_DOCKED && s.last.dock == VV_DEV_BOTTOM && s.changes == 1);
    press_part(ui, "Open in a window");
    CHECK(s.last.dock == VV_DEV_WINDOW && s.changes == 2);
    press_part(ui, "Show logs below");
    CHECK(vivid_devtools_view(ui, tools(), &v) && v.drawer && says(ui, "No messages", true));
    vivid_devtools_drawer(ui, tools(), false);
    rest(ui);
    CHECK(vivid_devtools_view(ui, tools(), &v) && !v.drawer);

    CHECK(vivid_focus_key(ui, vv_dev_key(panel(ui), "Developer tools", 1)));
    key(ui, VV_RIGHT);
    CHECK(s.last.what == VV_DEV_OPENED && s.last.tab == VV_DEV_REQUESTS && panel(ui)->tab == VV_DEV_REQUESTS);
    key(ui, VV_LEFT); key(ui, VV_LEFT);
    CHECK(panel(ui)->tab == VV_DEV_AUDIT);
    key(ui, VV_HOME);
    CHECK(panel(ui)->tab == VV_DEV_ELEMENTS);
    key(ui, VV_END);
    CHECK(panel(ui)->tab == VV_DEV_AUDIT);
    vivid_devtools_tab(ui, tools(), (VividDevTab)99);
    CHECK(panel(ui)->tab == VV_DEV_AUDIT);

    vivid_devtools_tab(ui, tools(), VV_DEV_ELEMENTS);
    CHECK(vivid_devtools_select(ui, tools(), vivid_key("root")));
    rest(ui);
    CHECK(vivid_focus_key(ui, vv_dev_key(panel(ui), "elements", 0)));
    const uint64_t root = panel(ui)->selected;
    key(ui, VV_LEFT);
    CHECK(vivid_keys_has(&panel(ui)->folded, root) && !says(ui, "Quiet words", true));
    key(ui, VV_RIGHT);
    CHECK(!vivid_keys_has(&panel(ui)->folded, root) && says(ui, "Quiet words", true));
    key(ui, VV_RIGHT);
    CHECK(panel(ui)->selected == element(ui, "page")->name_id);
    key(ui, VV_UP);
    CHECK(panel(ui)->selected == root);
    key(ui, VV_HOME); key(ui, VV_LEFT); key(ui, VV_LEFT);
    CHECK(panel(ui)->selected == panel(ui)->tree.items[0].name_id);
    key(ui, VV_ENTER); key(ui, VV_END);
    vivid_devtools_tab(ui, tools(), VV_DEV_LAYERS);
    vivid_keys_set(&vv_dev(ui)->panels->folded, root, true);
    CHECK(vivid_devtools_select(ui, tools(), vivid_key("words")) && panel(ui)->tab == VV_DEV_ELEMENTS &&
        !vivid_keys_has(&panel(ui)->folded, root));
    rest(ui);
    CHECK(says(ui, "Quiet words", true));

    CHECK(vivid_focus_key(ui, vv_dev_key(panel(ui), "filter", VV_DEV_ELEMENTS + 1)));
    vivid_text(ui, "quiet");
    rest(ui);
    CHECK(!strcmp(panel(ui)->filters[VV_DEV_ELEMENTS], "quiet") && says(ui, "Quiet words", true) &&
        !says(ui, "TextInput", true));
    vivid_text(ui, "zzz");
    rest(ui);
    CHECK(says(ui, "No element matches", true));
    key(ui, VV_ESCAPE);
    CHECK(!*panel(ui)->filters[VV_DEV_ELEMENTS] && says(ui, "Textbox", true) &&
        says(ui, "TextInput", true) == named);

    press_part(ui, "Close");
    CHECK(s.closed == 1 && !s.shown && !vv_dev(ui)->panels && !vivid_changed(ui));
    vivid_devtools_tab(ui, tools(), VV_DEV_LOGS);
    vivid_destroy(ui);
}

static void picking(void) {
    State s = {.shown = true, .tab = VV_DEV_LOGS};
    Vivid *ui = vivid_create(&app, &s);
    frame(ui);
    rest(ui);
    press_part(ui, "Select an element");
    CHECK(panel(ui)->picking && s.last.what == VV_DEV_PICKING && s.last.picking);
    const VividRect words = rect_of(ui, "words"), save = rect_of(ui, "save");
    vivid_pointer(ui, words.x + 5, words.y + 5, -1);
    rest(ui);
    CHECK(panel(ui)->over == element(ui, "words")->name_id && panel(ui)->lit.element == panel(ui)->over);
    NEAR(panel(ui)->lit.rect.x, words.x);
    click(ui, save.x + save.w / 2, save.y + save.h / 2);
    CHECK(s.presses == 0 && !panel(ui)->picking && panel(ui)->tab == VV_DEV_ELEMENTS && !s.last.picking);
    const VvElement *e = &panel(ui)->tree.items[vv_dev_tree_find(&panel(ui)->tree, panel(ui)->selected)];
    CHECK(e->rect.x >= save.x && e->rect.y >= save.y && e->rect.x + e->rect.w <= save.x + save.w + 1);
    click(ui, save.x + save.w / 2, save.y + save.h / 2);
    CHECK(s.presses == 1);

    vivid_devtools_pick(ui, tools(), true);
    rest(ui);
    press_part(ui, "Select an element");
    CHECK(!panel(ui)->picking);
    vivid_devtools_pick(ui, tools(), true);
    rest(ui);
    CHECK(vivid_focus_key(ui, vv_dev_key(panel(ui), "elements", 0)));
    key(ui, VV_ESCAPE);
    CHECK(!panel(ui)->picking);
    vivid_devtools_pick(ui, tools(), true);
    rest(ui);
    vivid_mouse(ui, (VividPointer){.kind = VV_POINTER_DOWN, .x = words.x + 5, .y = words.y + 5,
        .button = VV_SECONDARY});
    CHECK(!panel(ui)->picking);
    rest(ui);

    CHECK(vivid_devtools_pick_at(ui, tools(), words.x + 2, words.y + 2));
    CHECK(panel(ui)->selected == element(ui, "words")->name_id);
    CHECK(!vivid_devtools_pick_at(ui, tools(), 1100, 300));
    CHECK(!vivid_devtools_pick_at(ui, tools(), -50, -50));
    vivid_destroy(ui);
}

static void recording(void) {
    State s = {.shown = true, .tab = VV_DEV_TIMELINES};
    Vivid *ui = vivid_create(&app, &s);
    frame(ui);
    rest(ui);
    VvDev *dev = vv_dev(ui);
    CHECK(!vivid_dev_recording(ui) && !dev->frame_count);
    press_part(ui, "record");
    CHECK(vivid_dev_recording(ui));
    rest(ui);
    CHECK(!vivid_changed(ui)); /* A recorded frame would cause another one. */
    const unsigned before = dev->frame_count;
    s.extra = true;
    ui->dirty = true;
    CHECK(rest(ui) == 2);
    CHECK(dev->frame_count == before + 1 && vv_dev_frame_at(dev, before)->nodes == panel(ui)->elements);
    s.moving = true;
    ui->dirty = true;
    for (int i = 0; i < 300; ++i) frame(ui);
    CHECK(dev->frame_count == VV_DEV_FRAMES && dev->events.count > VV_DEV_FRAMES);
    CHECK(vv_dev_frame_at(dev, 0)->start < vv_dev_frame_at(dev, VV_DEV_FRAMES - 1)->start &&
        vv_dev_rate(dev) > 0);
    s.moving = false;
    rest(ui);
    CHECK(!vivid_changed(ui));
    s.shown = false;
    ui->dirty = true;
    rest(ui);
    CHECK(!vivid_dev_recording(ui) && !dev->panels);
    const unsigned frames = dev->frame_count, events = dev->events.count;
    frame(ui);
    CHECK(dev->frame_count == frames && dev->events.count == events);
    vivid_destroy(ui);
}

static void idle(void) {
    State s = {.shown = true};
    Vivid *ui = vivid_create(&app, &s);
    vivid_dev_start(ui, (VividDevLimits){0});
    VV_DEV_NOTE(ui, VV_DEV_ERROR, "One");
    vivid_dev_begin(ui, (VividDevRequest){.url = "https://a.example/pending"});
    frame(ui);
    vivid_devtools_drawer(ui, tools(), true);
    for (unsigned t = 0; t < VV_DEV_TABS; ++t) {
        vivid_devtools_tab(ui, tools(), (VividDevTab)t);
        CHECK(rest(ui) < 6 && !vivid_changed(ui) && !isfinite(vivid_deadline(ui)));
    }
    s.noted = true;
    ui->dirty = true;
    CHECK(rest(ui) < 6 && !vivid_changed(ui));
    vivid_destroy(ui);
}
