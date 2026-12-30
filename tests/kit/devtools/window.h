static bool told(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui;
    State *s = context;
    s->opened += e->kind == VV_CHANGE;
    return false;
}

static void windows(void) {
    State s = {0};
    Vivid *ui = vivid_create(&app, &s);
    frame(ui);
    Vivid *own = vivid_devtools_open(ui, (VividDevTools){.key = "tools", .on = told, .context = &s});
    CHECK(own && own != ui);
    frame(own);
    rest(own);
    rest(ui);
    CHECK(panel(ui)->target == ui && panel(ui)->ui == own && element(ui, "words"));
    CHECK(says(own, "Quiet words", false));
    rest(own);
    CHECK(!vivid_changed(ui) && !vivid_changed(own) && !isfinite(vivid_deadline(ui)) &&
        !isfinite(vivid_deadline(own)));
    CHECK(element(ui, "words") && !strcmp(element(ui, "words")->name, "Text"));

    s.extra = true;
    ui->dirty = true;
    rest(ui);
    CHECK(vivid_poll(own, now));
    rest(own);
    CHECK(says(own, "One more", false));
    ui->dirty = true;
    rest(ui);
    CHECK(!vivid_poll(own, now));

    vivid_devtools_pick(own, tools(), true);
    CHECK(vivid_changed(ui));
    rest(ui);
    const VividRect words = rect_of(ui, "words");
    vivid_pointer(ui, words.x + 3, words.y + 3, -1);
    rest(ui);
    CHECK(panel(ui)->lit.element == element(ui, "words")->name_id);
    click(ui, words.x + 3, words.y + 3);
    rest(own);
    CHECK(!panel(ui)->picking && panel(ui)->selected == element(ui, "words")->name_id && s.opened >= 2);

    vivid_devtools_record(own, tools(), true);
    rest(own);
    const unsigned before = vv_dev(ui)->frame_count;
    frame(own);
    CHECK(vv_dev(ui)->frame_count == before);
    frame(ui);
    CHECK(vv_dev(ui)->frame_count == before + 1);

    Vivid *second = vivid_open(ui, &app, &s);
    frame(second);
    Vivid *other = vivid_devtools_open(second, (VividDevTools){0});
    frame(other);
    rest(other);
    vivid_devtools_pick(other, vivid_key("devtools"), true);
    frame(second);
    vivid_destroy(second);
    CHECK(vivid_poll(other, now));
    rest(other);
    CHECK(!vv_dev(ui)->panels->target && !vv_dev(ui)->panels->picking &&
        says(other, "The inspected window is closed", false));
    CHECK(vivid_window_state(other).hidden);
    vivid_destroy(other);

    vivid_destroy(own);
    CHECK(!vv_dev(ui)->panels && !vv_dev(ui)->recording && vivid_poll(ui, now));
    rest(ui);
    CHECK(!vivid_changed(ui));
    vivid_destroy(ui);
}
