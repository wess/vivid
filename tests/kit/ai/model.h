static const VividModel kinds[] = {
    {"large", "Large", "For hard problems", 1000000, {12, 60, 0}}, {"small", "Small", NULL, 128000,
    {0.4, 1.6, 0}}, {"plain", NULL, NULL, 0, {0}},
};
static VividModelPicker picker;
static double paid;
static bool priced(Vivid *ui, const VividEvent *e, void *context) {
    (void)ui; (void)context;
    if (e->kind == VV_CHANGE) paid = ((const VividModel *)e->data)->pricing.input;
    return false;
}

static void picker_scene(Vivid *ui, VividId parent) {
    vivid_modelpicker(ui, parent, picker);
    PushButton("Next", .key = "next");
}

static VividKey model_row(size_t i) { return vivid_indexkey(sub("model", "row"), i); }

static void picking(Vivid *ui) {
    const VividKey field = vivid_key("model"), list = sub("model", "panel");
    picker = (VividModelPicker){.label = "Model", .key = "model", .models = kinds, .count = 3,
        .selected = "small", .action = TOLD, .on = priced};
    stage(ui, picker_scene);
    CHECK(has(ui, "\"Small\"") && has(ui, "128k") && !shown(ui, list));
    NEAR(of(ui, field).h, 36);
    press(ui, field);
    settle(ui);
    CHECK(shown(ui, list) && has(ui, "For hard problems") && has(ui, "1.0M context") &&
        has(ui, "\"plain\"") && of(ui, list).w >= 260);
    press(ui, model_row(0));
    CHECK(sent[VV_CHANGE] == 1 && last.index == 0 && !strcmp(said, "large") &&
        paid == 12 && !shown(ui, list));
    vivid_focus_key(ui, field);
    key(ui, VV_DOWN, 0);
    settle(ui);
    CHECK(shown(ui, list));
    key(ui, VV_DOWN, 0);
    key(ui, VV_ENTER, 0);
    CHECK(sent[VV_CHANGE] == 2 && last.index == 2 && !strcmp(said, "plain") && vivid_key_focused(ui, field));
    key(ui, VV_SPACE, 0);
    settle(ui);
    type(ui, "l");
    key(ui, VV_ENTER, 0);
    CHECK(sent[VV_CHANGE] == 3 && last.index == 0);
    key(ui, VV_ENTER, 0);
    settle(ui);
    key(ui, VV_ENTER, 0);
    CHECK(sent[VV_CHANGE] == 3 && !shown(ui, list));
    key(ui, VV_ENTER, 0);
    settle(ui);
    key(ui, VV_ESCAPE, 0);
    CHECK(!shown(ui, list) && vivid_key_focused(ui, field));
    press(ui, field);
    settle(ui);
    click(ui, 5, 480);
    CHECK(!shown(ui, list) && sent[VV_CHANGE] == 3);
    settle(ui);
    CHECK(idle(ui));
    picker.selected = "gone";
    picker.label = NULL;
    settle(ui);
    CHECK(has(ui, "Select a model"));
    picker.models = NULL;
    settle(ui);
    press(ui, field);
    settle(ui);
    CHECK(has(ui, "No models"));
    key(ui, VV_DOWN, 0);
    key(ui, VV_ENTER, 0);
    CHECK(sent[VV_CHANGE] == 3);
    picker.disabled = true;
    settle(ui);
    press(ui, field);
    settle(ui);
    CHECK(!shown(ui, list));
}

static void picking_many(Vivid *ui) {
    enum { MANY = 30000 };
    VividModel *many = calloc(MANY, sizeof(*many));
    char (*names)[16] = calloc(MANY, sizeof(*names));
    for (size_t i = 0; i < MANY; ++i) {
        snprintf(names[i], sizeof(names[i]), "m%zu", i);
        many[i] = (VividModel){names[i], names[i], i % 2 ? "A detail" : NULL, i, {0}};
    }
    picker = (VividModelPicker){.key = "model", .models = many, .count = MANY,
        .selected = "m20000", .action = TOLD};
    stage(ui, picker_scene);
    vivid_focus_key(ui, vivid_key("model"));
    key(ui, VV_ENTER, 0);
    settle(ui);
    CHECK(shown(ui, model_row(20000)) && !shown(ui, model_row(5)) && !vivid_stats(ui).overflow);
    const VividRect r = of(ui, model_row(20000)), in = of(ui, sub("model", "panel"));
    CHECK(r.y >= in.y - 0.5f && r.y + r.h <= in.y + in.h + 0.5f);
    key(ui, VV_END, 0);
    settle(ui);
    key(ui, VV_ENTER, 0);
    CHECK(sent[VV_CHANGE] == 1 && last.index == MANY - 1 && !strcmp(said, "m29999"));
    scene = NULL;
    settle(ui);
    free(many);
    free(names);
}

static VividModelSettings tune;
static void settings_scene(Vivid *ui, VividId parent) { vivid_modelsettings(ui, parent, tune); }
static void settings(Vivid *ui) {
    const VividKey warmth = sub("tune", "temperature"), tokens = sub("tune", "tokens");
    tune = (VividModelSettings){.key = "tune", .temperature = 0.7, .action = TOLD};
    stage(ui, settings_scene);
    CHECK(has(ui, "0.70") && has(ui, "Temperature") && has(ui, "Max tokens") &&
        has(ui, "\"1024\"") && idle(ui));
    vivid_focus_key(ui, warmth);
    key(ui, VV_RIGHT, 0);
    CHECK(sent[VV_CHANGE] == 1 && last.index == VV_MODEL_TEMPERATURE && fabs(number - 0.75) < 1e-9 &&
        last.key == vivid_key("tune"));
    key(ui, VV_END, 0);
    CHECK(number == 2);
    vivid_focus_key(ui, tokens);
    key(ui, VV_UP, 0);
    CHECK(last.index == VV_MODEL_TOKENS && number == 1280);
    tune.max_tokens = 3000;
    tune.ceiling = 2000;
    settle(ui);
    CHECK(has(ui, "\"2000\""));
    key(ui, 'a', VV_COMMAND);
    type(ui, "1500");
    CHECK(last.index == VV_MODEL_TOKENS && number == 1500);
    tune.max_tokens = 1500;
    key(ui, 'a', VV_COMMAND);
    type(ui, "99999");
    key(ui, VV_ENTER, 0);
    CHECK(number == 2000);
    key(ui, 'a', VV_COMMAND);
    type(ui, "0");
    key(ui, VV_ENTER, 0);
    CHECK(number == 1);
    vivid_blur(ui);
    settle(ui);
    press(ui, sub("tune", "more"));
    CHECK(number == 1756 && last.index == VV_MODEL_TOKENS);
    press(ui, sub("tune", "less"));
    CHECK(number == 1244);
    tune.max_tokens = 1900;
    settle(ui);
    press(ui, sub("tune", "more"));
    CHECK(number == 2000);
    tune.max_tokens = 2000;
    settle(ui);
    forget();
    press(ui, sub("tune", "more"));
    CHECK(!sent[VV_CHANGE]);
    tune.temperature = 9;
    settle(ui);
    CHECK(has(ui, "2.00"));
    tune.temperature = (double)NAN;
    settle(ui);
    CHECK(has(ui, "1.00"));
    forget();
    tune.disabled = true;
    settle(ui);
    const VividRect r = of(ui, warmth);
    click(ui, r.x + 20, r.y + r.h / 2);
    CHECK(!sent[VV_CHANGE]);
}
