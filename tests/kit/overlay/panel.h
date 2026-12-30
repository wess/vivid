static void popover(Vivid *ui, State *s) {
    enter(ui, s, (State){.scene = PANELS});
    click_key(ui, "filter");
    CHECK(layers(ui) == 1 && s->changes == 1 && s->value == 1 && vivid_popover_shown(ui, "filter"));
    CHECK(vivid_focused(ui, "one"));
    for (int i = 0; i < 4; ++i) {
        key(ui, VV_TAB);
        CHECK(vivid_focused(ui, "one") || vivid_focused(ui, "pick"));
    }
    click_key(ui, "one");
    CHECK(s->presses == 1 && layers(ui) == 1 && !s->behind);
    click_key(ui, "pick");
    CHECK(layers(ui) == 2);
    key(ui, VV_ESCAPE);
    CHECK(layers(ui) == 1 && vivid_focused(ui, "pick"));
    key(ui, VV_ESCAPE);
    CHECK(layers(ui) == 0 && s->value == 0 && s->changes == 2 && vivid_focused(ui, "filter"));
    key(ui, VV_DOWN);
    CHECK(layers(ui) == 1);
    click_key(ui, "filter");
    CHECK(layers(ui) == 0 && s->changes == 4);
    click_key(ui, "filter");
    click_key(ui, "save");
    CHECK(layers(ui) == 0 && s->presses == 2);

    CHECK(vivid_popover_show(ui, "filter", true));
    frame(ui);
    CHECK(layers(ui) == 1 && vivid_popover_show(ui, "filter", false) &&
        !vivid_popover_show(ui, "nobody", true));
    frame(ui);
    CHECK(layers(ui) == 0);
    click_key(ui, "own");
    CHECK(vivid_popover_shown(ui, "apart") && rect_of(ui, "body").w > 0);
    NEAR(rect_of(ui, "body").x - vivid_theme(ui)->spacing[1], rect_of(ui, "own").x);
    click_key(ui, "own");
    CHECK(!vivid_popover_shown(ui, "apart") && vivid_focused(ui, "own"));
    vivid_popover_show(ui, "filter", true);
    s->scene = MENUS;
    for (int i = 0; i < 3; ++i) { frame(ui); vivid_popover_shown(ui, "filter"); }
    CHECK(!vivid_popover_show(ui, "filter", false));
    s->scene = PANELS;
    frame(ui);
    CHECK(layers(ui) == 0 && !vivid_popover_shown(ui, "filter"));

    enter(ui, s, (State){.scene = PANELS, .controlled = true, .open = true});
    CHECK(layers(ui) == 1 && !vivid_popover_show(ui, "filter", false));
    key(ui, VV_ESCAPE);
    CHECK(!s->open && layers(ui) == 0 && s->changes == 1);
    s->open = s->off = true;
    frame(ui);
    CHECK(layers(ui) == 0 && idle(ui));
}

static void hovercard(Vivid *ui, State *s) {
    enter(ui, s, (State){.scene = PANELS});
    hover_key(ui, "ada");
    rest(ui, 0.2);
    CHECK(layers(ui) == 0 && isfinite(vivid_deadline(ui)) && !vivid_changed(ui));
    CHECK(!vivid_hovercard_shown(ui, "card"));
    rest(ui, 0.2);
    CHECK(layers(ui) == 1 && !isfinite(vivid_deadline(ui)) && vivid_hovercard_shown(ui, "card"));
    CHECK(!vivid_hovercard_shown(ui, "ada") && !vivid_hovercard_shown(ui, NULL));
    const VividRect from = rect_of(ui, "ada");
    move(ui, from.x + 10, from.y + from.h + 3);
    hover_key(ui, "follow");
    rest(ui, 1);
    CHECK(layers(ui) == 1);
    click_key(ui, "follow");
    CHECK(s->presses == 1 && layers(ui) == 1);
    move(ui, 600, 500);
    rest(ui, 0.1);
    CHECK(layers(ui) == 1);
    rest(ui, 0.1);
    CHECK(layers(ui) == 0 && idle(ui) && !vivid_hovercard_shown(ui, "card"));
    hover_key(ui, "ada");
    move(ui, 600, 500);
    rest(ui, 0.5);
    CHECK(layers(ui) == 0);
    hover_key(ui, "ada");
    rest(ui, 0.4);
    key(ui, VV_ESCAPE);
    rest(ui, 0.6);
    CHECK(layers(ui) == 0 && !isfinite(vivid_deadline(ui)));
    move(ui, 600, 500);
    hover_key(ui, "ada");
    rest(ui, 0.4);
    CHECK(layers(ui) == 1 && vivid_hovercard_hide(ui, "card") && !vivid_hovercard_hide(ui, "card"));
    frame(ui);
    CHECK(layers(ui) == 0);
    move(ui, 600, 500);
    vivid_focus(ui, "save");
    for (int i = 0; i < 8 && !vivid_focused(ui, "ada"); ++i) key(ui, VV_TAB);
    rest(ui, 0.4);
    CHECK(vivid_focused(ui, "ada") && layers(ui) == 1);
    s->off = true;
    frame(ui);
    CHECK(layers(ui) == 0 && !vivid_hovercard_shown(ui, "card") && idle(ui));
    s->off = false;
    rest(ui, 0.5);
    CHECK(vivid_hovercard_shown(ui, "card"));
    s->scene = COVERS;
    for (int i = 0; i < 3; ++i) { frame(ui); vivid_hovercard_shown(ui, "card"); }
    CHECK(!vivid_hovercard_shown(ui, "card") && !vivid_hovercard_hide(ui, "card"));
}

static void tooltip(Vivid *ui, State *s) {
    enter(ui, s, (State){.scene = PANELS});
    hover_key(ui, "tip");
    rest(ui, 0.4);
    CHECK(layers(ui) == 0 && !vivid_changed(ui));
    rest(ui, 0.2);
    const VividRect tip = rect_of(ui, "tip"), bubble = rect_of(ui, "bubble");
    CHECK(layers(ui) == 1);
    NEAR(tip.x + tip.w / 2, bubble.x + bubble.w / 2);
    NEAR(tip.y + tip.h + 6, bubble.y);
    click_key(ui, "tip");
    rest(ui, 1);
    CHECK(s->presses == 1 && layers(ui) == 0);
    move(ui, 600, 500);
    rest(ui, 1);
    hover_key(ui, "tip");
    rest(ui, 0.6);
    CHECK(layers(ui) == 1);
    move(ui, 600, 500);
    CHECK(layers(ui) == 0);
    hover_key(ui, "tip");
    frame(ui);
    CHECK(layers(ui) == 1);
    s->off = true;
    frame(ui);
    CHECK(layers(ui) == 0 && idle(ui));
}
