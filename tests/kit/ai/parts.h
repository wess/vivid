static const char *label;
static void waiting_scene(Vivid *ui, VividId parent) { Thinking(label, .key = "wait"); }
static void waiting(Vivid *ui) {
    label = "Searching the web";
    stage(ui, waiting_scene);
    CHECK(has(ui, "Searching the web") && !idle(ui));
    label = NULL;
    frame(ui);
    CHECK(has(ui, "\"Thinking\""));
    scene = NULL;
    settle(ui);
    CHECK(idle(ui));
}

static char stream[8192];
static bool done, unwrapped;
static void stream_scene(Vivid *ui, VividId parent) {
    Column(.width = unwrapped ? 0 : 300, .align = unwrapped ? VV_START : VV_STRETCH)
        StreamingText(stream, .key = "stream", .no_caret = done, .action = TOLD);
}

static VividRect caret(Vivid *ui) {
    const VividId first = vv_lookup(ui, vivid_key("stream"));
    return vv_stream_caret(ui, first, ui->count, of(ui, sub("stream", "stream")), 14);
}

static void streaming(Vivid *ui) {
    *stream = 0;
    done = unwrapped = false;
    stage(ui, stream_scene);
    CHECK(of(ui, sub("stream", "stream")).h > 14 && caret(ui).x == 0);
    CHECK(isfinite(vivid_deadline(ui)) && !vivid_changed(ui));
    const double wait = vivid_deadline(ui) - now;
    CHECK(wait > 0 && wait <= 0.451);

    snprintf(stream, sizeof(stream), "Some words");
    settle(ui);
    VividRect r = of(ui, vivid_key("stream")), c = caret(ui);
    CHECK(c.x > 50 && c.x < 100 && c.y >= r.y && c.y + c.h <= r.y + r.h);
    const float height = r.h;
    const VividRect before = c;
    snprintf(stream, sizeof(stream),
        "Some words that go on until they need another line, and then a bit more");
    settle(ui);
    c = caret(ui);
    r = of(ui, vivid_key("stream"));
    CHECK(c.y > before.y + 10 && c.y + c.h <= r.y + r.h && c.x < 300);
    snprintf(stream, sizeof(stream),
        "Words\n\n```c\nint a_long_line_of_code_that_does_not_fit_in_the_box = 1 + 2 + 3 + 4;\nint b;");
    settle(ui);
    c = caret(ui);
    r = of(ui, vivid_key("stream"));
    CHECK(c.x > 20 && c.x < 100 && c.y > r.y + 40 && c.y + c.h <= r.y + r.h);
    *strrchr(stream, '\n') = 0;
    settle(ui);
    c = caret(ui);
    CHECK(c.x > 250 && c.x + c.w <= 300.01f);
    snprintf(stream, sizeof(stream), "- one\n- two");
    settle(ui);
    c = caret(ui);
    r = of(ui, vivid_key("stream"));
    CHECK(c.x > 30 && c.y > r.y + 18);

    snprintf(stream, sizeof(stream), "Some words");
    settle(ui);
    done = true;
    settle(ui);
    NEAR(of(ui, vivid_key("stream")).h, height);
    CHECK(idle(ui));
    done = false;
    unwrapped = true;
    settle(ui);
    c = caret(ui);
    r = of(ui, vivid_key("stream"));
    CHECK(c.x >= r.x + r.w);

    ui->hub->reduced_motion = true;
    settle(ui);
    CHECK(idle(ui));
    ui->hub->reduced_motion = false;

    snprintf(stream, sizeof(stream), "[link](https://a.dev/x)");
    settle(ui);
    press(ui, vivid_indexkey(sub("stream", "text"), 0));
    CHECK(sent[VV_URL] == 1 && !strcmp(said, "https://a.dev/x"));
}

static bool open, off, silent, writes;
static void reasoning_scene(Vivid *ui, VividId parent) {
    Reasoning("First *this*, then [that](b.html).\n\n- [ ] a box", .key = "why", .open = open,
        .streaming = writes, .disabled = off, .action = silent ? 0 : TOLD);
    PushButton("Next", .key = "next");
}

static void reasoning(Vivid *ui) {
    open = off = silent = writes = false;
    stage(ui, reasoning_scene);
    const VividKey why = vivid_key("why");
    CHECK(has(ui, "Reasoning") && !has(ui, "First") && of(ui, why).h >= 24 && of(ui, why).w < 200);
    press(ui, why);
    CHECK(sent[VV_CHANGE] == 1 && last.value == 1 && last.key == why);
    CHECK(!has(ui, "First"));
    open = true;
    settle(ui);
    CHECK(has(ui, "First this, then that.") && idle(ui));
    press(ui, why);
    CHECK(sent[VV_CHANGE] == 2 && last.value == 0);
    vivid_focus_key(ui, why);
    key(ui, VV_SPACE, 0);
    key(ui, VV_ENTER, 0);
    CHECK(sent[VV_CHANGE] == 4);
    forget();
    const VividKey text = sub("why", "text");
    vivid_focus_key(ui, vivid_indexkey(vivid_subkey(text, "text"), 0));
    key(ui, VV_ENTER, 0);
    CHECK(sent[VV_URL] == 1 && !strcmp(said, "b.html") && last.key == why);
    VividRect r = of(ui, text);
    click(ui, r.x + 8, r.y + r.h - 10);
    CHECK(!sent[VV_CHANGE]);
    writes = true;
    settle(ui);
    CHECK(has(ui, "Thinking\\u2026") || has(ui, "Thinking\u2026"));
    off = true;
    settle(ui);
    press(ui, why);
    CHECK(!sent[VV_CHANGE]);
    off = false;
    silent = true;
    settle(ui);
    vivid_blur(ui);
    key(ui, VV_TAB, 0);
    key(ui, VV_TAB, 0);
    CHECK(!vivid_key_focused(ui, why));
}

static VividToolCall call;
static void tool_scene(Vivid *ui, VividId parent) { vivid_toolcall(ui, parent, call); }
static void tools(Vivid *ui) {
    static char big[400000];
    const VividKey tool = vivid_key("tool");
    call = (VividToolCall){.name = "read_file", .key = "tool", .arguments = "{\"path\": \"a.c\"}",
        .result = "int main", .meta = "0.2 s", .action = TOLD};
    stage(ui, tool_scene);
    CHECK(has(ui, "Queued") && has(ui, "read_file") && has(ui, "0.2 s") && !has(ui, "path") && idle(ui));
    CHECK(of(ui, tool).h >= 24);
    press(ui, tool);
    CHECK(sent[VV_CHANGE] == 1 && last.value == 1);
    call.open = true;
    call.status = VV_TOOL_DONE;
    settle(ui);
    CHECK(has(ui, "Done") && has(ui, "Arguments") && has(ui, "path") && has(ui, "Result") &&
        has(ui, "int main") && idle(ui));
    vivid_focus_key(ui, tool);
    key(ui, VV_ENTER, 0);
    CHECK(sent[VV_CHANGE] == 2 && last.value == 0);
    call.status = VV_TOOL_FAILED;
    settle(ui);
    CHECK(has(ui, "Failed") && has(ui, "\"Error\"") && !has(ui, "Result") && idle(ui));
    call.status = VV_TOOL_RUNNING;
    settle(ui);
    CHECK(has(ui, "Running") && !idle(ui));
    call.status = (VividToolStatus)77;
    settle(ui);
    CHECK(has(ui, "Failed"));

    for (size_t i = 0; i + 1 < sizeof(big); ++i) big[i] = i % 20 == 19 ? '\n' : 'x';
    call.status = VV_TOOL_DONE;
    call.result = big;
    settle(ui);
    const VividKey result = vivid_subkey(tool, "result"), rows = vivid_scrollarea_view(result);
    VividRect r = of(ui, result);
    CHECK(r.h <= 281 && r.h > 200 && vivid_scroll_limit(ui, rows).y > 1000 &&
        has(ui, "Shows the first 63 KB of 390 KB."));
    CHECK(!vivid_stats(ui).overflow && idle(ui));
    wheel(ui, r.x + 50, r.y + 50, 60);
    NEAR(vivid_scroll_offset(ui, rows).y, 60);
    vivid_focus_key(ui, result);
    CHECK(vivid_key_focused(ui, result));
    key(ui, VV_END, 0);
    NEAR(vivid_scroll_offset(ui, rows).y, vivid_scroll_limit(ui, rows).y);
    memset(big, 0xff, sizeof(big) - 1);
    settle(ui);
    memset(big, 'y', sizeof(big) - 1);
    settle(ui);
    CHECK(!vivid_stats(ui).overflow);

    forget();
    call = (VividToolCall){.name = "deploy", .key = "tool", .action = TOLD};
    settle(ui);
    press(ui, tool);
    CHECK(!sent[VV_CHANGE]);
    call.expandable = true;
    settle(ui);
    press(ui, tool);
    CHECK(sent[VV_CHANGE] == 1);
    call.disabled = true;
    settle(ui);
    press(ui, tool);
    CHECK(sent[VV_CHANGE] == 1);
    call = (VividToolCall){.key = "tool", .result = "x", .open = true};
    settle(ui);
    press(ui, tool);
    CHECK(sent[VV_CHANGE] == 1 && has(ui, "\"Tool\""));
}
