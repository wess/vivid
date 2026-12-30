static VividComposer prompt;
static bool answers;
static char order[8];
static bool in_order(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui; (void)context;
    if (e->kind == VV_SUBMIT || e->kind == VV_CHANGE)
        snprintf(order + strlen(order), sizeof(order) - strlen(order), "%c",
            e->kind == VV_SUBMIT ? 's' : *e->text ? 'c' : '0');
    if (e->kind == VV_SUBMIT && answers) prompt.busy = true;
    return false;
}

static void composer_scene(Vivid *ui, VividId parent) { vivid_composer(ui, parent, prompt); }

static const char *draft(Vivid *ui) {
    return vivid_editor_text(ui->nodes[vv_lookup(ui, vivid_key("prompt"))].desc.editor);
}

static void composing(Vivid *ui) {
    const VividKey text = vivid_key("prompt"), go = sub("prompt", "send"), stop = sub("prompt", "stop"),
        attach = sub("prompt", "attach");
    answers = false;
    *order = 0;
    prompt = (VividComposer){.placeholder = "Ask", .key = "prompt", .hint = "Enter sends",
        .attachments = true, .action = TOLD, .on = in_order};
    stage(ui, composer_scene);
    CHECK(shown(ui, go) && !shown(ui, stop) && has(ui, "Enter sends") && has(ui, "\"Message\""));
    const float line = of(ui, vivid_subkey(text, "frame")).h;
    NEAR(of(ui, go).h, line);
    NEAR(of(ui, attach).h, line);
    vivid_focus_key(ui, text);
    key(ui, VV_ENTER, 0);
    press(ui, go);
    vivid_focus_key(ui, text);
    type(ui, "  ");
    key(ui, VV_ENTER, VV_SHIFT);
    key(ui, VV_ENTER, 0);
    CHECK(!sent[VV_SUBMIT] && !strcmp(draft(ui), "  \n"));
    vivid_editor_set(ui->nodes[vv_lookup(ui, text)].desc.editor, "");
    frame(ui);
    forget();
    *order = 0;
    type(ui, "Hi");
    key(ui, VV_ENTER, VV_SHIFT);
    CHECK(of(ui, vivid_subkey(text, "frame")).h > line + 10);
    NEAR(of(ui, go).y + of(ui, go).h, of(ui, vivid_subkey(text, "frame")).y +
        of(ui, vivid_subkey(text, "frame")).h);
    CHECK(sent[VV_CHANGE] == 2 && !strcmp(said, "Hi\n") && !sent[VV_SUBMIT]);
    type(ui, "you");
    key(ui, VV_ENTER, 0);
    CHECK(sent[VV_SUBMIT] == 1 && sent[VV_CHANGE] == 4 && !strcmp(order, "cccs0") &&
        !*draft(ui) && last.key == text);
    settle(ui);
    NEAR(of(ui, vivid_subkey(text, "frame")).h, line);
    key(ui, 'z', VV_COMMAND);
    CHECK(!strcmp(draft(ui), "Hi\nyou"));

    forget();
    vivid_blur(ui);
    answers = true;
    VividRect r = of(ui, go);
    for (int i = 0; i < 4; ++i) {
        vivid_mouse(ui, (VividPointer){.kind = i % 2 ? VV_POINTER_UP : VV_POINTER_DOWN, .x = r.x + 5,
            .y = r.y + 5, .button = VV_PRIMARY, .clicks = 1 + i / 2});
        frame(ui);
    }
    CHECK(sent[VV_SUBMIT] == 1 && !sent[VV_DISMISS] && prompt.busy && vivid_key_focused(ui, text));
    settle(ui);
    CHECK(shown(ui, stop) && !shown(ui, go));
    type(ui, "Next");
    key(ui, VV_ENTER, 0);
    CHECK(sent[VV_SUBMIT] == 1 && !strcmp(draft(ui), "Next"));
    press(ui, stop);
    CHECK(sent[VV_DISMISS] == 1 && last.key == text);
    vivid_focus_key(ui, text);
    key(ui, VV_ESCAPE, 0);
    CHECK(sent[VV_DISMISS] == 2);
    prompt.busy = false;
    settle(ui);
    key(ui, VV_ESCAPE, 0);
    CHECK(sent[VV_DISMISS] == 2);
    press(ui, attach);
    CHECK(sent[VV_PRESS] == 1 && last.key == text);

    vivid_focus_key(ui, text);
    for (int i = 0; i < 30; ++i) key(ui, VV_ENTER, VV_SHIFT);
    settle(ui);
    const float most = of(ui, vivid_subkey(text, "frame")).h;
    CHECK(most > 12 * 20 && most < 13 * 22 + 16);
    prompt.max_rows = 4;
    settle(ui);
    CHECK(of(ui, vivid_subkey(text, "frame")).h < most / 2);

    forget();
    prompt.disabled = true;
    settle(ui);
    press(ui, go);
    press(ui, attach);
    click(ui, 50, of(ui, vivid_subkey(text, "frame")).y + 10);
    type(ui, "x");
    key(ui, VV_ENTER, 0);
    CHECK(!sent[VV_SUBMIT] && !sent[VV_PRESS] && !sent[VV_CHANGE] && !sent[VV_DISMISS]);
    settle(ui);
    CHECK(idle(ui));
}

static char held[64];
static bool holds(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui; (void)context;
    if (e->kind == VV_CHANGE) snprintf(held, sizeof(held), "%s", e->text);
    if (e->kind == VV_SUBMIT) CHECK(!strcmp(held, e->text));
    return false;
}

static void composing_value(Vivid *ui) {
    snprintf(held, sizeof(held), "A draft");
    prompt = (VividComposer){.key = "prompt", .value = held, .action = TOLD, .on = holds};
    stage(ui, composer_scene);
    CHECK(!strcmp(draft(ui), "A draft"));
    vivid_focus_key(ui, vivid_key("prompt"));
    key(ui, VV_END, 0);
    type(ui, "!");
    key(ui, VV_ENTER, 0);
    settle(ui);
    CHECK(sent[VV_SUBMIT] == 1 && !*held && !*draft(ui));
    VividEditor *own = vivid_editor((VividEditorOptions){.multiline = true});
    vivid_editor_set(own, "Mine");
    prompt = (VividComposer){.key = "prompt", .editor = own, .action = TOLD};
    stage(ui, composer_scene);
    press(ui, sub("prompt", "send"));
    CHECK(sent[VV_SUBMIT] == 1 && !*vivid_editor_text(own));
    scene = NULL;
    settle(ui);
    vivid_editor_free(own);
}
