static VividPoint offset(const Vivid *ui, const char *key) {
    return vivid_scroll_offset(ui, vivid_scrollarea_view(vivid_key(key)));
}

static VividRect bar(const Vivid *ui, const char *key, const char *name) {
    VividRect r = {-1, -1, -1, -1};
    vivid_rect(ui, vivid_subkey(vivid_scrollarea_view(vivid_key(key)), name), &r);
    return r;
}

static void point(Vivid *ui, float x, float y, int button) { vivid_pointer(ui, x, y, button); frame(ui); }

static void check_areas(Vivid *ui, State *s) {
    CHECK(idle(ui));
    NEAR(rect_of(ui, "limited").h, 10); NEAR(rect_of(ui, "area").h, 100);
    const VividRect r = bar(ui, "area", "bary");
    NEAR(r.x + r.w, rect_of(ui, "area").x + 200); NEAR(r.h, 100);
    point(ui, r.x + 6, r.y + 10, 1);
    CHECK(offset(ui, "area").y == 0);
    point(ui, r.x + 6, r.y + 45.5f, -1);
    NEAR(offset(ui, "area").y, 450);
    point(ui, r.x - 300, r.y + 400, -1);
    NEAR(offset(ui, "area").y, 900);
    point(ui, r.x + 6, r.y + 10, -1);
    point(ui, r.x + 6, r.y + 10, 0);
    NEAR(offset(ui, "area").y, 0);
    point(ui, r.x + 6, r.y + 50, -1);
    CHECK(offset(ui, "area").y == 0);
    point(ui, r.x + 6, r.y + 50, 1);
    NEAR(offset(ui, "area").y, (50 - 2.5 - 12) / 71 * 900);
    point(ui, r.x + 6, r.y + 50, 0);
    vivid_wheel(ui, r.x + 6, r.y + 50, -5000);
    frame(ui);
    CHECK(offset(ui, "area").y == 0);
    CHECK(vivid_focus(ui, "area"));
    key(ui, VV_DOWN); CHECK(offset(ui, "area").y > 0);
    key(ui, VV_END); NEAR(offset(ui, "area").y, 900);
    key(ui, VV_HOME); CHECK(offset(ui, "area").y == 0);
    CHECK(vivid_focus(ui, "across"));
    key(ui, VV_RIGHT); NEAR(offset(ui, "across").x, 40);
    key(ui, VV_END); NEAR(offset(ui, "across").x, 800);
    key(ui, VV_PAGE_UP); NEAR(offset(ui, "across").x, 620);
    key(ui, VV_HOME); CHECK(offset(ui, "across").x == 0);
    const VividRect x = bar(ui, "both", "barx"), y = bar(ui, "both", "bary");
    point(ui, x.x + 150, x.y + 6, 1); point(ui, x.x + 150, x.y + 6, 0);
    point(ui, y.x + 6, y.y + 60, 1); point(ui, y.x + 6, y.y + 60, 0);
    CHECK(offset(ui, "both").x > 100 && offset(ui, "both").y > 100);
    vivid_wheel(ui, x.x + 50, x.y + 6, -1000);
    frame(ui);
    CHECK(offset(ui, "both").x == 0);
    CHECK(bar(ui, "bare", "bary").w < 0 && bar(ui, "across", "bary").w < 0);
    vivid_blur(ui);
    vivid_pointer(ui, 1, 1400, -1);

    s->bars = VV_BARS_ACTIVE;
    settle(ui);
    CHECK(idle(ui));
    vivid_wheel(ui, r.x - 50, r.y + 50, 100);
    frame(ui);
    CHECK(offset(ui, "area").y == 100 && vivid_deadline(ui) < now + 1);
    now = vivid_deadline(ui) + 0.05;
    frame(ui);
    CHECK(vivid_changed(ui));
    CHECK(idle(ui));
    vivid_wheel(ui, r.x - 50, r.y + 50, 5000);
    s->shrink = true;
    CHECK(idle(ui) && offset(ui, "area").y == 0);
    point(ui, r.x + 6, r.y + 90, 1); point(ui, r.x + 6, r.y + 90, 0);
    CHECK(offset(ui, "area").y == 0);
    s->shrink = false;
    s->bars = VV_BARS_OVERFLOW;
}
