#include "../check.h"

#include <vivid/kit.h>
#include "../../src/internal.h"

static double now;
static void frame(Vivid *ui) { vivid_frame(ui, 1000, 700, 1, now += 0.016); }
static void rest(Vivid *ui, double seconds) { for (const double end = now + seconds; now < end;) frame(ui); }
static void press(Vivid *ui, const char *key) {
    const VividRect r = rect_of(ui, key);
    for (int down = 1; down >= 0; --down) {
        vivid_pointer(ui, r.x + r.w / 2, r.y + r.h / 2, down);
        frame(ui);
    }
}

static bool shows(const Vivid *ui, const char *text) {
    for (VividId id = 1; id <= ui->count; ++id)
        if (ui->nodes[id].desc.text && strstr(ui->nodes[id].desc.text, text)) return true;
    return false;
}

enum { STEPS = 5, RUN = 1, REWIND, REPLAY, BADGE };
typedef struct { VividPlayer run; unsigned epoch, landed; } List;
static const VividTrack run_tracks[] = {{.prop = VV_PROP_CUSTOM, .to = STEPS},
    {.prop = VV_PROP_WIDTH, .to = 280}};
static const VividMotion run = {.tracks = run_tracks, .count = 2, .duration = 0.9f * STEPS,
    .ease = VV_EASE_LINEAR};

static void row(Vivid *ui, VividId parent, const List *l, unsigned i, float reached) {
    const VividTheme *t = vivid_theme(ui);
    const VividStagger rise = {.step = 0.07f, .start = 0.12f};
    VividMotion enter = vivid_motion_enter(VV_SLIDE_LEFT, 18);
    enter.duration = 0.38f;
    enter.ease = VV_EASE_OUT_BACK;
    enter.delay = vivid_stagger(&rise, i, STEPS);
    const VividKey key = vivid_indexkey(vivid_key("row"), l->epoch * STEPS + i);
    const VividPose pose = vivid_play(ui, key, &enter);
    const bool done = reached >= (float)i + 1, working = !done && reached > (float)i;
    VividNode node = {.id = vivid_indexkey(vivid_key("line"), i), .flow = VV_ROW, .align = VV_CENTER,
        .gap = 9, .pad = VV_XY(10, 7), .radius = 7, .fill = t->hover};
    vivid_pose(&node, &pose);
    VV_INSIDE(vivid_node(ui, parent, node)) {
        VividNode dot = {.width = 8, .height = 8, .radius = 4, .fill = done ||
            working ? t->success : t->dimmed};
        if (working) {
            const VividMotion pulse = vivid_motion_pulse();
            const VividPose breath = vivid_play(ui, vivid_subkey(key, "pulse"), &pulse);
            vivid_pose(&dot, &breath);
        }
        vivid_node(ui, parent, dot);
        Label(vivid_format(ui, "Step %u%s", i + 1, done ? " done" : working ? " working" : ""),
            .dimmed = !done && !working);
    }
}

static void list_view(Vivid *ui, const void *data) {
    const List *l = data;
    const float length = vivid_motion_length(&run), at = vivid_player_time(ui, &l->run, length);
    const VividPose pose = vivid_motion_pose(&run, at);
    Paper(.width = 360) {
        Stack(.gap = VV_SM) {
            Title("Release checklist", .order = 4);
            for (unsigned i = 0; i < STEPS; ++i)
                row(ui, parent, l, i, vivid_pose_value(&pose, VV_PROP_CUSTOM, 0));
            Column(.width = 280, .height = 6, .radius = 3) Column(.key = "bar",
                .width = vivid_pose_value(&pose, VV_PROP_WIDTH, 0) + 0.01f, .height = 6) {}
            Group() {
                PushButton(vivid_player_running(ui, &l->run, length) ? "Pause" : "Run",
                    .key = "run", .action = RUN);
                PushButton("Rewind", .key = "rewind", .variant = VV_LIGHT, .action = REWIND);
                PushButton("Replay", .key = "replay", .variant = VV_SUBTLE, .action = REPLAY);
                Presence(.key = "shipped", .open = at >= length, .effect = VV_SLIDE_LEFT,
                    .action = BADGE) Badge("shipped");
            }
        }
    }
}

static Vivid *listed;
static bool list_update(void *data, VividEvent e) {
    List *l = data;
    const float length = vivid_motion_length(&run);
    if (e.action == RUN && e.kind == VV_PRESS) vivid_player_toggle(listed, &l->run, length);
    else if (e.action == REWIND && e.kind == VV_PRESS) vivid_player_stop(&l->run, length);
    else if (e.action == REPLAY && e.kind == VV_PRESS) l->epoch++;
    else if (e.action == BADGE && e.kind == VV_CHANGE) l->landed += e.value == 1;
    else return false;
    return true;
}

static void checklist(void) {
    List l = {0};
    Vivid *ui = listed = vivid_create(&(VividApp){.view = list_view, .update = list_update}, &l);
    frame(ui);
    const VividKey first = vivid_indexkey(vivid_key("line"), 0);
    VividRect r = {0}, later = {0};
    vivid_rect(ui, first, &r);
    rest(ui, 1.5);
    vivid_rect(ui, first, &later);
    CHECK(r.x > later.x + 5 && !vivid_changed(ui) && !shows(ui, "shipped"));
    press(ui, "run");
    rest(ui, 1.3);
    CHECK(shows(ui, "Pause") && shows(ui, "Step 1 done") && shows(ui, "Step 2 working") &&
        !shows(ui, "Step 3 "));
    NEAR(rect_of(ui, "bar").w / 280, 1.35 / 4.5);
    press(ui, "run");
    rest(ui, 1);
    CHECK(shows(ui, "Step 2 working") && shows(ui, "Run"));
    press(ui, "run");
    rest(ui, 4);
    CHECK(shows(ui, "Step 5 done") && shows(ui, "shipped") && l.landed == 1);
    press(ui, "rewind");
    rest(ui, 0.6);
    CHECK(!shows(ui, "shipped") && !shows(ui, "done") && l.landed == 1 && !vivid_changed(ui));
    press(ui, "replay");
    rest(ui, 0.05);
    vivid_rect(ui, first, &r);
    CHECK(r.x > later.x + 5);
    vivid_destroy(ui);
}

static const VividTrack out_tracks[] = {{.prop = VV_PROP_X, .to = 220}}, drop_tracks[] = {{.prop = VV_PROP_Y,
    .to = 30}, {.prop = VV_PROP_RADIUS, .from = 10, .to = 28}}, back_tracks[] = {{.prop = VV_PROP_X,
    .from = 220}, {.prop = VV_PROP_Y, .from = 30}, {.prop = VV_PROP_RADIUS, .from = 28, .to = 10}};
static const VividMotion slide = {.tracks = out_tracks, .count = 1, .duration = 0.62f,
    .ease = VV_EASE_OUT_CUBIC}, drop = {.tracks = drop_tracks, .count = 2, .duration = 0.52f,
    .ease = VV_EASE_OUT_ELASTIC}, home = {.tracks = back_tracks, .count = 3, .duration = 0.72f,
    .ease = VV_EASE_IN_OUT_SINE};
static const VividStep orbit_steps[] = {{.motion = &slide}, {.motion = &drop},
    {.motion = &home, .offset = 0.14f}};
static const VividSequence orbit = {.steps = orbit_steps, .count = 3, .loops = VV_FOREVER};

static void orbit_view(Vivid *ui, const void *data) {
    const VividTheme *t = vivid_theme(ui);
    const VividKeyframe colors[] = {{.color = t->primary, .duration = 0.5f}, {.color = t->danger,
        .ease = VV_EASE_OUT_EXPO}};
    const VividTrack track = {.prop = VV_PROP_FILL, .from_color = t->danger, .frames = colors, .count = 2};
    const VividMotion swatch = {.tracks = &track, .count = 1, .duration = 1.1f, .ease = VV_EASE_IN_OUT};
    Animated(.key = "swatch", .motion = &swatch) Column(.width = 56, .height = 56) {}
    Animated(.key = "stage", .sequence = &orbit, .player = data) Column(.key = "ball",
        .width = 56, .height = 56) {}
}

static void orbits(void) {
    VividPlayer player = {0};
    const float length = vivid_sequence_length(&orbit);
    CHECK(isinf(length));
    Vivid *ui = vivid_create(&(VividApp){.view = orbit_view}, &player);
    frame(ui);
    const float start = rect_of(ui, "ball").x;
    rest(ui, 1.2);
    CHECK(rect_of(ui, "ball").x == start && !vivid_changed(ui));
    vivid_player_play(ui, &player, length);
    rest(ui, 0.7);
    NEAR(rect_of(ui, "ball").x, start + 220);
    rest(ui, 0.5);
    NEAR(rect_of(ui, "ball").x, start + 220);
    rest(ui, 0.82);
    CHECK(rect_of(ui, "ball").x < start + 60);
    vivid_player_seek(ui, &player, 0.62f, length);
    vivid_player_speed(ui, &player, 0.5f, length);
    vivid_player_reverse(ui, &player, length);
    const float before = vivid_player_time(ui, &player, length);
    rest(ui, 0.4);
    CHECK(fabsf(before - vivid_player_time(ui, &player, length) - 0.2f) < 0.03f);
    vivid_destroy(ui);
}

enum { WRITE = 1, MODEL };
typedef struct { VividChat *chat; const char *pending, *model; VividUsage usage; bool busy; } Talk;
static const VividModel models[] = {
    {"large", "Large", "Deepest reasoning", 200000, {15, 75, 0}}, {"medium", "Medium",
        "Speed and depth", 200000, {3, 15, 0}}};
static void talk_view(Vivid *ui, const void *data) {
    const Talk *s = data;
    const VividModel *model = &models[!strcmp(s->model, "medium")];
    Row(.width = VV_FILL, .height = VV_FILL, .gap = 24, .pad = VV_XY(20, 20)) {
        Column(.width = VV_FILL, .height = VV_FILL, .gap = 10) {
            ChatView(.key = "chat", .chat = s->chat, .pending = s->pending, .reading = 680,
                .empty = "Ask anything.");
            Composer("Message", .key = "box", .attachments = true, .hint = "Enter sends", .busy = s->busy,
                .autofocus = true, .action = WRITE);
        }
        Stack(.width = 280) {
            ModelPicker("Model", .key = "model", .models = models, .count = 2,
                .selected = s->model, .action = MODEL);
            TokenMeter("Context", .used = vivid_usage_total(s->usage), .limit = model->context);
            Cost("Session", .usage = s->usage, .pricing = model->pricing, .breakdown = true);
        }
    }
}

static bool talk_update(void *data, VividEvent e) {
    Talk *s = data;
    if (e.action == MODEL && e.kind == VV_CHANGE) { s->model = models[e.index].id; return true; }
    if (e.action != WRITE) return false;
    if (e.kind == VV_SUBMIT) {
        vivid_chat_add(s->chat, (VividTurn){.role = VV_CHAT_USER, .text = e.text});
        s->usage = vivid_usage_add(s->usage, (VividUsage){.input = strlen(e.text)});
        s->pending = "Thinking";
        s->busy = true;
    } else if (e.kind == VV_DISMISS) {
        vivid_chat_end(s->chat, NULL);
        s->pending = NULL;
        s->busy = false;
    } else return false;
    return true;
}

static void talking(void) {
    Talk s = {.chat = vivid_chat(), .model = "medium"};
    Vivid *ui = vivid_create(&(VividApp){.view = talk_view, .update = talk_update}, &s);
    rest(ui, 0.1);
    CHECK(shows(ui, "Ask anything.") && shows(ui, "Enter sends"));
    vivid_text(ui, "Hello");
    frame(ui);
    vivid_keyboard(ui, VV_ENTER, 0);
    rest(ui, 0.1);
    CHECK(vivid_chat_count(s.chat) == 1 && shows(ui, "Hello") && shows(ui, "Thinking") && s.usage.input == 5);
    s.pending = NULL;
    vivid_chat_reply(s.chat);
    vivid_chat_write(s.chat, "Some **bo");
    frame(ui);
    vivid_chat_write(s.chat, "ld** words");
    rest(ui, 0.1);
    CHECK(shows(ui, "Some bold words") && !shows(ui, "Thinking"));
    vivid_keyboard(ui, VV_ESCAPE, 0);
    rest(ui, 0.1);
    CHECK(!s.busy && !vivid_chat_turn(s.chat, 1)->streaming && !vivid_chat_write(s.chat, "late"));
    vivid_destroy(ui);
    vivid_chat_free(s.chat);
}

typedef struct { bool checked; int64_t plan; unsigned requests; char name[32]; } Small;
enum { FETCH = 1, WARN, NOTIFY, PLAN, NAME, TOOLS };
static const VividOption plans[] = {{.label = "Free"}, {.label = "Pro"}, {.label = "Team"}};
static void small_view(Vivid *ui, const void *data) {
    const Small *s = data;
    Row(.width = VV_FILL, .height = VV_FILL) {
        Stack(.width = VV_FILL, .gap = VV_LG) {
            Title("A small app", .order = 2);
            TextInput("Project", .key = "name", .value = s->name, .action = NAME);
            Group(.gap = VV_SM) {
                PushButton("Fetch items", .key = "fetch", .action = FETCH);
                PushButton("Warn", .key = "warn", .variant = VV_LIGHT, .color = VV_YELLOW, .action = WARN);
            }
            Card() {
                Checkbox("Email notifications", .key = "notify", .checked = s->checked, .action = NOTIFY);
                RadioGroup("Plan", .key = "plan", .options = plans, .count = 3,
                    .selected = s->plan, .action = PLAN);
                Group(.gap = VV_XS) { Badge("stable", .color = VV_GREEN); Badge("1.0", .variant = VV_LIGHT); }
            }
            Alert("Nothing here opens a socket.", .variant = VV_LIGHT);
        }
        Divider(.vertical = true);
        DevTools(.key = "tools", .width = 520, .tab = VV_DEV_REQUESTS, .action = TOOLS);
    }
}

static Vivid *small_window;
static bool small_update(void *data, VividEvent e) {
    Small *s = data;
    Vivid *ui = small_window;
    if (e.action == FETCH && e.kind == VV_PRESS) {
        const VividDevPair sent[] = {{"Accept", "application/json"}};
        const uint64_t id = vivid_dev_begin(ui,
            (VividDevRequest){.url = vivid_format(ui, "https://api.example.com/items?page=%u", ++s->requests),
            .kind = VV_DEV_FETCH, .sent = sent, .sent_count = 1, .source = VV_DEV_HERE});
        const bool failed = s->requests % 2 == 0;
        vivid_dev_finish(ui, id, (VividDevRequest){.status = failed ? 503 : 200,
            .state = failed ? VV_DEV_FAILED : VV_DEV_FINISHED, .error = failed ? "timed out" : NULL,
            .phases = {[VV_DEV_DNS] = 0.004, [VV_DEV_WAITING] = 0.02}, .transferred = 4200});
        return true;
    }
    if (e.action == WARN && e.kind == VV_PRESS) {
        const VividDevPair more[] = {{"budget", "16.7 ms"}};
        vivid_dev_log(ui, (VividDevLog){.level = VV_DEV_WARNING, .message = "Too slow", .details = more,
            .detail_count = 1, .source = VV_DEV_HERE});
        VV_DEV_MEASURE(ui, VV_DEV_WORK, "reindex") s->plan = 1;
        return true;
    }
    if (e.action == NOTIFY && e.kind == VV_CHANGE) { s->checked = e.value > 0; return true; }
    if (e.action == PLAN && e.kind == VV_CHANGE) { s->plan = e.index; return true; }
    return false;
}

static void reporting(void) {
    Small s = {.checked = true};
    Vivid *ui = small_window = vivid_create(&(VividApp){.view = small_view, .update = small_update}, &s);
    const VividDevEntry saved[] = {{"theme", "dark", NULL}};
    CHECK(vivid_dev_start(ui, (VividDevLimits){0}));
    vivid_dev_storage(ui, (VividDevStorage){.id = "prefs", .name = "example.preferences",
        .entries = saved, .count = 1});
    rest(ui, 0.1);
    press(ui, "fetch");
    press(ui, "fetch");
    press(ui, "warn");
    press(ui, "notify");
    rest(ui, 0.1);
    VividDevRequested requests[4];
    VividDevLogged logs[4];
    CHECK(vivid_dev_requests(ui, requests, 4) == 2 && requests[0].request.status == 503 &&
        requests[1].request.status == 200);
    CHECK(vivid_dev_logs(ui, logs, 4) == 1 && !strcmp(logs[0].log.message, "Too slow") &&
        s.plan == 1 && !s.checked);
    VividDevView at;
    CHECK(vivid_devtools_view(ui, vivid_key("tools"), &at));
    CHECK(at.tab == VV_DEV_REQUESTS && shows(ui, "503") && shows(ui, "2 requests"));
    vivid_devtools_tab(ui, vivid_key("tools"), VV_DEV_STORAGE);
    rest(ui, 0.1);
    CHECK(shows(ui, "example.preferences"));
    vivid_destroy(ui);
}

typedef struct { VividEditor *editor; char opened[64]; } Notes;

static void notes_view(Vivid *ui, const void *data) {
    MarkdownEditor(((const Notes *)data)->editor, .key = "notes", .readonly = true, .action = 1);
}

static bool notes_update(void *data, VividEvent e) {
    if (e.kind != VV_URL) return false;
    snprintf(((Notes *)data)->opened, sizeof(((Notes *)data)->opened), "%s", e.text);
    return true;
}

static void notes(void) {
    Notes n = {.editor = vivid_editor((VividEditorOptions){.multiline = true})};
    vivid_editor_set(n.editor,
        "[[Roadmap|the roadmap page]] and ==more==\n\n- [x] draft\n    - [ ] call\n\n> one\n> > two\n");
    Vivid *ui = vivid_create(&(VividApp){.view = notes_view, .update = notes_update}, &n);
    rest(ui, 0.1);
    const VividRect r = rect_of(ui, "notes");
    for (int down = 1; down >= 0; --down) { vivid_pointer(ui, r.x + 40, r.y + 14, down); frame(ui); }
    if (strcmp(n.opened, "Roadmap")) fprintf(stderr, "opened %s\n", n.opened);
    CHECK(!strcmp(n.opened, "Roadmap"));
    vivid_destroy(ui);
    vivid_editor_free(n.editor);
}

int main(void) {
    checklist();
    orbits();
    talking();
    reporting();
    notes();
    return REPORT("Scenes");
}
