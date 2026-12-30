static void confirm(Vivid *ui, State *s) {
    enter(ui, s, (State){.scene = DIALOGS});
    vivid_focus(ui, "save");
    s->open = true;
    frame(ui);
    frame(ui);
    CHECK(vivid_key_focused(ui, part("confirm", "confirm")));
    key(ui, VV_ENTER);
    CHECK(s->submits == 1 && !s->open && !s->shuts && vivid_focused(ui, "save"));
    s->open = s->danger = true;
    frame(ui);
    frame(ui);
    CHECK(vivid_key_focused(ui, part("confirm", "cancel")));
    key(ui, VV_ENTER);
    CHECK(s->submits == 1 && s->shuts == 1);
    s->open = true;
    frame(ui);
    key(ui, VV_ESCAPE);
    s->open = true;
    frame(ui);
    click(ui, 5, 5);
    CHECK(s->shuts == 3 && !s->open && !s->behind && idle(ui));
}

static void nested(Vivid *ui, State *s) {
    enter(ui, s, (State){.scene = DIALOGS, .picked = VV_NO_OPTION});
    vivid_focus(ui, "save");
    s->nested = true;
    frame(ui);
    click_key(ui, "pick");
    CHECK(layers(ui) == 2);
    key(ui, VV_DOWN);
    key(ui, VV_ENTER);
    CHECK(s->picked == 0 && layers(ui) == 1 && vivid_focused(ui, "pick"));
    vivid_focus(ui, "more");
    key(ui, VV_DOWN);
    CHECK(layers(ui) == 2);
    key(ui, VV_ENTER);
    CHECK(s->order[0] == COPY && layers(ui) == 1 && vivid_focused(ui, "more"));
    click_key(ui, "more");
    click_key(ui, "pick");
    CHECK(s->nested);
    key(ui, VV_ESCAPE);
    CHECK(layers(ui) == 1);
    s->visible = true;
    rest(ui, 0.3);
    CHECK(layers(ui) == 2 && vivid_focused(ui, "done") == false);
    click_key(ui, "done");
    rest(ui, 0.3);
    CHECK(layers(ui) == 1 && s->nested && !s->visible && s->presses == 0);
    key(ui, VV_ESCAPE);
    CHECK(layers(ui) == 0 && !s->nested && vivid_focused(ui, "save"));
    s->nested = s->sticky = true;
    frame(ui);
    click(ui, 5, 5);
    CHECK(s->nested);
    vivid_activate(ui, "Close");
    frame(ui);
    CHECK(!s->nested && idle(ui));
}

static void drawers(Vivid *ui, State *s) {
    static const VividRect places[] = {{280, 0, 360, 520}, {0, 0, 360, 520},
        {0, 0, 640, 360}, {0, 160, 640, 360}};
    const VividKey box = part("inner", "dialog");
    for (int side = 0; side < 4; ++side) {
        enter(ui, s, (State){.scene = DIALOGS, .nested = true, .side = (VividDrawerSide)side});
        s->visible = true;
        frame(ui);
        VividRect r = {0};
        CHECK(vivid_changed(ui) && vivid_rect(ui, box, &r));
        const float away = fabsf(r.x - places[side].x) + fabsf(r.y - places[side].y);
        CHECK(away > 100);
        rest(ui, 0.3);
        CHECK(vivid_rect(ui, box, &r) && !vivid_changed(ui));
        NEAR(r.x, places[side].x);
        NEAR(r.y, places[side].y);
        NEAR(r.w, places[side].w);
        NEAR(r.h, places[side].h);
        key(ui, VV_ESCAPE);
        CHECK(s->shuts == 1 && layers(ui) == 2 && vivid_changed(ui));
        rest(ui, 0.1);
        CHECK(vivid_rect(ui, box, &r));
        CHECK(fabsf(r.x - places[side].x) + fabsf(r.y - places[side].y) > 100);
        rest(ui, 0.15);
        CHECK(layers(ui) == 1 && idle(ui));
    }
}

static void leaving(Vivid *ui, State *s) {
    enter(ui, s, (State){.scene = DRAWER, .visible = true});
    CHECK(layers(ui) == 1);
    s->visible = false;
    rest(ui, 0.3);
    vivid_focus(ui, "save");
    s->visible = true;
    rest(ui, 0.3);
    vivid_focus(ui, "done");
    s->visible = false;
    frame(ui);
    CHECK(layers(ui) == 1 && vivid_focused(ui, "save") && vivid_rect(ui, vivid_key("done"), NULL));
    key(ui, VV_ESCAPE);
    CHECK(!s->shuts && !vivid_focus(ui, "done") && !vivid_activate(ui, "done") &&
        !vivid_activate(ui, "Close"));
    click_key(ui, "done");
    CHECK(s->steps == 0);
    click_key(ui, "save");
    CHECK(s->presses == 1 && layers(ui) == 1);
    key(ui, VV_TAB);
    CHECK(vivid_focused(ui, "after"));
    vivid_keyboard(ui, VV_TAB, VV_SHIFT);
    frame(ui);
    CHECK(vivid_focused(ui, "save"));
    VividRect half = {0}, more = {0};
    CHECK(vivid_rect(ui, part("inner", "dialog"), &half));
    s->visible = true;
    frame(ui);
    frame(ui);
    CHECK(vivid_rect(ui, part("inner", "dialog"), &more) && more.x < half.x + 1 && more.x > 280);
    rest(ui, 0.3);
    CHECK(vivid_activate(ui, "done") && s->steps == 1 && !s->visible);
    rest(ui, 0.3);
    CHECK(layers(ui) == 0 && vivid_focused(ui, "save"));
    s->visible = true;
    rest(ui, 0.3);
    click_key(ui, "list");
    CHECK(layers(ui) == 2);
    s->visible = false;
    frame(ui);
    CHECK(vivid_focused(ui, "save"));
    key(ui, VV_TAB);
    CHECK(vivid_focused(ui, "after"));
    rest(ui, 0.3);
    s->visible = true;
    rest(ui, 0.3);
    s->visible = false;
    vivid_focus(ui, "after");
    rest(ui, 0.3);
    CHECK(layers(ui) == 0 && vivid_focused(ui, "after") && idle(ui));
    ui->hub->reduced_motion = true;
    vivid_focus(ui, "save");
    s->visible = true;
    frame(ui);
    CHECK(layers(ui) == 1);
    s->visible = false;
    frame(ui);
    CHECK(layers(ui) == 0 && vivid_focused(ui, "save"));
    ui->hub->reduced_motion = false;
}

static void shades(Vivid *ui, State *s) {
    const float one = vivid_theme(ui)->dark ? 0.6f : 0.5f;
    float sum = 0;
    enter(ui, s, (State){.scene = DIALOGS});
    CHECK(darker(ui, &sum) == 0);
    s->nested = true;
    frame(ui);
    CHECK(darker(ui, &sum) == 1 && fabsf(sum - one) < 0.01f);
    s->visible = true;
    for (int i = 0; i < 20; ++i) { frame(ui); CHECK(darker(ui, &sum) == 1 && fabsf(sum - one) < 0.01f); }
    s->open = true;
    vivid_dialog(ui, (VividDialog){.title = "Hosted"});
    frame(ui);
    CHECK(layers(ui) == 4 && darker(ui, &sum) == 1 && fabsf(sum - one) < 0.01f);
    s->nested = s->visible = false;
    frame(ui);
    CHECK(layers(ui) == 2 && darker(ui, &sum) == 1 && fabsf(sum - one) < 0.01f);
    s->open = false;
    vivid_dialog_close(ui, 0);
    frame(ui);
    CHECK(darker(ui, &sum) == 0 && layers(ui) == 0);
    enter(ui, s, (State){.scene = DRAWER});
    float last = 0;
    s->visible = true;
    for (int i = 0; i < 20; ++i) { frame(ui); CHECK(darker(ui, &sum) <= 1 && sum >= last); last = sum; }
    CHECK(fabsf(last - one) < 0.01f);
    s->visible = false;
    for (int i = 0; i < 20; ++i) { frame(ui); CHECK(darker(ui, &sum) <= 1 && sum <= last); last = sum; }
    CHECK(last == 0);
    enter(ui, s, (State){.scene = PALETTE, .count = 4, .open = true, .nested = true});
    CHECK(layers(ui) == 2 && darker(ui, &sum) == 1 && fabsf(sum - one) < 0.01f);
    enter(ui, s, (State){.scene = TOURS, .count = 3, .nested = true});
    CHECK(darker(ui, &sum) == 1);
    s->open = true;
    rest(ui, 0.4);
    CHECK(darker(ui, &sum) == 0 && layers(ui) == 3);
}

static unsigned dropped;
static void drop(void *context) { dropped += *(unsigned *)context; }

static unsigned bodies;
static void body(Vivid *ui, VividId parent, void *context) {
    (void)context;
    bodies++;
    Text("Body", .key = "hosted body", .width = VV_FILL);
}

static void kinds(Vivid *ui, State *s, unsigned *one) {
    const unsigned shuts = s->shuts, submits = s->submits, before = dropped;
    const uint64_t drawer = vivid_dialog(ui, (VividDialog){.title = "Side", .kind = VV_DIALOG_DRAWER,
        .side = VV_DRAWER_LEFT, .width = 222, .body = body, .context = one, .drop = drop, .action = HOSTED});
    const VividKey key = vivid_subkey(vivid_indexkey(vivid_key("vivid dialogs"), drawer), "dialog");
    VividRect r;
    rest(ui, 0.4);
    CHECK(vivid_dialog_count(ui) == 2 && vivid_rect(ui, key, &r) && r.x == 0 &&
        r.w == 222 && r.h == ui->height);
    CHECK(vivid_dialog_close(ui, drawer) && !vivid_dialog_close(ui, drawer) && vivid_dialog_count(ui) == 1);
    bodies = 0;
    frame(ui);
    frame(ui);
    CHECK(bodies == 2 && dropped == before && vivid_rect(ui, key, &r) && r.x < 0);
    rest(ui, 0.4);
    CHECK(dropped == before + 1 && !vivid_rect(ui, key, &r));
    CHECK(vivid_dialog_close(ui, vivid_dialog(ui, (VividDialog){.kind = VV_DIALOG_DRAWER,
        .context = one, .drop = drop})));
    frame(ui);
    CHECK(dropped == before + 2);

    char text[] = "Delete it?", yes[] = "Delete";
    for (unsigned agree = 0; agree < 2; ++agree) {
        const uint64_t ask = vivid_dialog(ui, (VividDialog){.kind = VV_DIALOG_CONFIRM, .title = "Sure",
            .message = text, .confirm = yes, .danger = true, .width = 500, .padding = VV_XS,
            .action = HOSTED, .index = 7});
        memset(text, 'x', sizeof(text) - 1);
        frame(ui);
        const VividKey own = vivid_indexkey(vivid_key("vivid dialogs"), ask);
        CHECK(vivid_rect(ui, vivid_subkey(own, "dialog"), &r) && r.w == 500 &&
            vivid_key_focused(ui, vivid_subkey(own, "cancel")));
        memcpy(text, "Delete it?", sizeof(text));
        CHECK(vivid_activate(ui, agree ? "Delete" : "Cancel"));
        frame(ui);
        CHECK(vivid_dialog_count(ui) == 1 && s->submits == submits + agree && s->shuts == shuts + 1);
    }

    const uint64_t plain = vivid_dialog(ui, (VividDialog){.width = 300, .height = 150, .no_close = true,
        .padding = VV_SCALE_NONE, .radius = VV_SCALE_NONE, .body = body, .context = one, .drop = drop});
    VividRect inside;
    frame(ui);
    CHECK(vivid_rect(ui, vivid_subkey(vivid_indexkey(vivid_key("vivid dialogs"), plain), "dialog"), &r) &&
        r.w == 300 && r.h == 150);
    CHECK(vivid_rect(ui, vivid_key("hosted body"), &inside) && inside.w == 300 &&
        inside.x == r.x && inside.y == r.y);
    CHECK(vivid_dialog_close(ui, plain));
    frame(ui);
    CHECK(dropped == before + 3);
}

static void host(Vivid *ui, State *s) {
    enter(ui, s, (State){.scene = DIALOGS});
    CHECK(!vivid_dialog_count(ui) && !vivid_dialog_close(ui, 0));
    vivid_focus(ui, "ask");
    key(ui, VV_ENTER);
    CHECK(s->asked == 1 && layers(ui) == 1);
    vivid_focus(ui, "again");
    key(ui, VV_ENTER);
    CHECK(s->asked == 2 && layers(ui) == 2 && vivid_dialog_count(ui) == 2);
    key(ui, VV_ESCAPE);
    CHECK(vivid_dialog_count(ui) == 1 && s->shuts == 1);
    key(ui, VV_ESCAPE);
    CHECK(layers(ui) == 0 && s->shuts == 2 && vivid_focused(ui, "ask"));
    unsigned one = 1;
    char title[8] = "Copied";
    const uint64_t first = vivid_dialog(ui, (VividDialog){.title = title, .context = &one,
        .drop = drop, .sticky = true});
    const uint64_t second = vivid_dialog(ui, (VividDialog){.context = &one, .drop = drop, .no_close = true});
    memset(title, 'x', 6);
    frame(ui);
    CHECK(first && second != first && layers(ui) == 2 && vivid_dialog_close(ui, first) &&
        !vivid_dialog_close(ui, first));
    frame(ui);
    CHECK(layers(ui) == 1 && dropped == 1);
    kinds(ui, s, &one);
    s->scene = MENUS;
    frame(ui);
    frame(ui);
    CHECK(dropped == 5 && !vivid_dialog_count(ui) && idle(ui));
}

static void loading(Vivid *ui, State *s) {
    enter(ui, s, (State){.scene = COVERS});
    CHECK(idle(ui));
    vivid_focus(ui, "next");
    s->visible = true;
    frame(ui);
    frame(ui);
    CHECK(isfinite(vivid_deadline(ui)) && !vivid_focused(ui, "next"));
    click_key(ui, "save");
    CHECK(!s->presses && !s->behind);
    for (int i = 0; i < 4; ++i) {
        key(ui, VV_TAB);
        CHECK(!vivid_focused(ui, "save") && !vivid_focused(ui, "next"));
    }
    vivid_blur(ui);
    s->visible = false;
    frame(ui);
    frame(ui);
    CHECK(vivid_focused(ui, "next"));
    key(ui, VV_ENTER);
    CHECK(s->presses == 1 && idle(ui));
}
