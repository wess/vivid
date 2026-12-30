#include "check.h"

#define TINY(a, b) CHECK(fabs((double)(a) - (double)(b)) < 0.001)
#define POSE(m, t, p) vivid_pose_value(&(VividPose[]){vivid_motion_pose(&m, t)}[0], p, -99)

static void curves(void) {
    for (unsigned e = 0; e < VV_EASES; ++e) {
        TINY(vivid_ease((VividEase)e, 0), 0);
        TINY(vivid_ease((VividEase)e, 1), 1);
        for (unsigned i = 0; i <= 100; ++i) {
            const float v = vivid_ease((VividEase)e, (float)i / 100);
            CHECK(isfinite(v) && v > -0.5f && v < 1.5f);
        }
    }
    TINY(vivid_ease(VV_EASE_AUTO, 0.3f), vivid_ease(VV_EASE_OUT, 0.3f));
    TINY(vivid_ease(VV_EASE_IN_CUBIC, 0.5f), 0.125);
    TINY(vivid_ease(VV_EASE_OUT_QUART, 0.5f), 1 - 0.0625);
    TINY(vivid_ease(VV_EASE_IN_OUT_SINE, 0.5f), 0.5);
    CHECK(vivid_ease(VV_EASE_OUT_BACK, 0.7f) > 1);
    TINY(vivid_steps(4, 0.3f), 0.25);
    TINY(vivid_steps(4, 1), 1);
    TINY(vivid_steps(0, 0.4f), 0.4);
}

static void motions(void) {
    const VividTrack move[] = {{VV_PROP_X, .from = 10, .to = 20},
                               {VV_PROP_FILL, .from_color = {0, 0, 0, 1}, .to_color = {1, 1, 1, 1}}};
    VividMotion m = {.tracks = move, .count = 2, .duration = 1, .delay = 0.5f, .end_delay = 0.5f,
        .ease = VV_EASE_LINEAR};
    TINY(vivid_motion_length(&m), 2);
    TINY(POSE(m, 0, VV_PROP_X), 10);
    TINY(POSE(m, 0.5f, VV_PROP_X), 10);
    TINY(POSE(m, 1, VV_PROP_X), 15);
    TINY(POSE(m, 1.75f, VV_PROP_X), 20);
    TINY(POSE(m, 9, VV_PROP_X), 20);
    TINY(POSE(m, 1, VV_PROP_Y), -99);
    const VividPose half = vivid_motion_pose(&m, 1);
    TINY(vivid_pose_color(&half, VV_PROP_FILL, (VividColor){0}).r, 0.5);
    TINY(half.progress, 0.5);
    CHECK(!half.finished && vivid_motion_pose(&m, 2).finished);
    m.travel = 3;
    TINY(POSE(m, 1, VV_PROP_X), 45);
    m.travel = 0;
    m.reversed = true;
    TINY(POSE(m, 0, VV_PROP_X), 20);
    TINY(POSE(m, 2, VV_PROP_X), 10);
    m = (VividMotion){.tracks = move, .count = 1, .duration = 1, .ease = VV_EASE_LINEAR,
        .loops = VV_FOREVER, .alternate = true};
    CHECK(isinf(vivid_motion_length(&m)));
    TINY(POSE(m, 0.25f, VV_PROP_X), 12.5);
    TINY(POSE(m, 1.25f, VV_PROP_X), 17.5);
    TINY(POSE(m, 2.25f, VV_PROP_X), 12.5);
    CHECK(!vivid_motion_pose(&m, 1e6f).finished);
    m.loops = 2;
    TINY(vivid_motion_length(&m), 2);
    TINY(POSE(m, 5, VV_PROP_X), 10);
    m.alternate = false;
    m.steps = 2;
    TINY(POSE(m, 0.4f, VV_PROP_X), 10);
    TINY(POSE(m, 0.6f, VV_PROP_X), 15);

    const VividKeyframe legs[] = {{.to = 10, .duration = 0.2f}, {.to = 0, .delay = 0.2f},
        {.to = 4, .ease = VV_EASE_IN}};
    const VividTrack path = {VV_PROP_Y, .frames = legs, .count = 3};
    const VividMotion k = {.tracks = &path, .count = 1, .duration = 1, .ease = VV_EASE_LINEAR};
    TINY(POSE(k, 0.1f, VV_PROP_Y), 5);
    TINY(POSE(k, 0.3f, VV_PROP_Y), 10);
    TINY(POSE(k, 0.55f, VV_PROP_Y), 5);
    TINY(POSE(k, 0.85f, VV_PROP_Y), 1);
    TINY(POSE(k, 1, VV_PROP_Y), 4);

    const VividMotion spring = {.tracks = move, .count = 1, .stiffness = 180, .damping = 12};
    const float length = vivid_motion_length(&spring);
    CHECK(length > 0.5f && length < 2);
    TINY(POSE(spring, length, VV_PROP_X), 20);
    float peak = 0;
    for (float t = 0; t < length; t += 0.01f) peak = fmaxf(peak, POSE(spring, t, VV_PROP_X));
    CHECK(peak > 20.5f && peak < 25);

    const VividTrack bad[] = {{VV_PROP_X, .from = NAN, .to = INFINITY}, {(VividProp)99, .to = 1}};
    const VividMotion odd = {.tracks = bad, .count = 2, .duration = NAN, .delay = -1,
        .end_delay = INFINITY, .loops = -5};
    for (unsigned i = 0; i < 6; ++i) {
        const VividPose p = vivid_motion_pose(&odd, (float[]){0, 0.1f, NAN, INFINITY, -INFINITY, 1e30f}[i]);
        CHECK(isfinite(p.values[VV_PROP_X]) && p.set == 1u << VV_PROP_X && isfinite(p.progress));
    }
    const VividMotion none = {0};
    CHECK(!vivid_motion_pose(&none, 1).set && !vivid_motion_pose(NULL, 1).set);
}

static void sequences(void) {
    const VividTrack x = {VV_PROP_X, .from = 0, .to = 10}, y = {VV_PROP_Y, .from = 0, .to = 10},
        back = {VV_PROP_X, .from = 10, .to = 0};
    const VividMotion right = {.tracks = &x, .count = 1, .duration = 1, .ease = VV_EASE_LINEAR};
    const VividMotion down = {.tracks = &y, .count = 1, .duration = 1, .ease = VV_EASE_LINEAR};
    const VividMotion left = {.tracks = &back, .count = 1, .duration = 1, .ease = VV_EASE_LINEAR};
    const VividStep steps[] = {{.motion = &right}, {.motion = &down, .offset = -0.5f, .name = "down"},
                               {.motion = &left, .place = VV_STEP_LABEL, .offset = 0.5f, .label = "down"}};
    VividSequence s = {.steps = steps, .count = 3};
    TINY(vivid_sequence_length(&s), 2);
    VividPose p = vivid_sequence_pose(&s, 0.25f);
    TINY(vivid_pose_value(&p, VV_PROP_X, -1), 2.5);
    TINY(vivid_pose_value(&p, VV_PROP_Y, -1), -1);
    p = vivid_sequence_pose(&s, 1.25f);
    TINY(vivid_pose_value(&p, VV_PROP_X, -1), 7.5);
    TINY(vivid_pose_value(&p, VV_PROP_Y, -1), 7.5);
    s.loops = VV_FOREVER;
    CHECK(isinf(vivid_sequence_length(&s)));
    p = vivid_sequence_pose(&s, 2.25f);
    TINY(vivid_pose_value(&p, VV_PROP_X, -1), 2.5);
    const VividStep with[] = {{.motion = &right, .place = VV_STEP_AT, .offset = 1}, {.motion = &down,
        .place = VV_STEP_WITH}};
    TINY(vivid_sequence_length(&(VividSequence){.steps = with, .count = 2}), 2);
    CHECK(!vivid_sequence_pose(NULL, 1).set && vivid_sequence_length(&(VividSequence){0}) == 0);
}

static void endless(void) {
    const VividTrack x = {VV_PROP_X, .from = 0, .to = 10}, y = {VV_PROP_Y, .from = 0, .to = 10},
        fill = {VV_PROP_GAP, .from = 0, .to = 10};
    const VividMotion right = {.tracks = &x, .count = 1, .duration = 1, .ease = VV_EASE_LINEAR};
    const VividMotion spin = {.tracks = &y, .count = 1, .duration = 2,
        .ease = VV_EASE_LINEAR, .loops = VV_FOREVER};
    const VividMotion after = {.tracks = &fill, .count = 1, .duration = 1, .ease = VV_EASE_LINEAR};
    const VividStep steps[] = {{.motion = &right}, {.motion = &spin}, {.motion = &after}};
    VividSequence s = {.steps = steps, .count = 3};
    for (unsigned way = 0; way < 4; ++way) {
        s.loops = way == 1 ? 3 : 0;
        s.alternate = way == 2;
        s.reversed = way == 3;
        CHECK(isinf(vivid_sequence_length(&s)));
        VividPose p = vivid_sequence_pose(&s, 0.5f);
        TINY(vivid_pose_value(&p, VV_PROP_X, -1), 5);
        TINY(vivid_pose_value(&p, VV_PROP_Y, -1), -1);
        TINY(p.progress, 0.125);
        p = vivid_sequence_pose(&s, 3.5f);
        TINY(vivid_pose_value(&p, VV_PROP_GAP, -1), 5);
        TINY(vivid_pose_value(&p, VV_PROP_Y, -1), 2.5);
        p = vivid_sequence_pose(&s, 1001.5f);
        TINY(vivid_pose_value(&p, VV_PROP_X, -1), 10);
        TINY(vivid_pose_value(&p, VV_PROP_Y, -1), 2.5);
        CHECK(!p.finished && p.progress == 1);
        CHECK(isfinite(vivid_sequence_pose(&s, INFINITY).values[VV_PROP_Y]) &&
            isfinite(vivid_sequence_pose(&s, NAN).progress));
    }
    s = (VividSequence){.steps = steps, .count = 3, .loops = VV_FOREVER};
    CHECK(isinf(vivid_sequence_length(&s)));
    const VividPose again = vivid_sequence_pose(&s, 4.25f);
    TINY(vivid_pose_value(&again, VV_PROP_X, -1), 2.5);
    TINY(vivid_pose_value(&again, VV_PROP_Y, -1), -1);
}

static void labels(void) {
    enum { STEPS = 300 };
    const VividTrack x = {VV_PROP_X, .from = 0, .to = 10}, y = {VV_PROP_Y, .from = 0, .to = 10};
    const VividMotion right = {.tracks = &x, .count = 1, .duration = 1, .ease = VV_EASE_LINEAR};
    const VividMotion down = {.tracks = &y, .count = 1, .duration = 1, .ease = VV_EASE_LINEAR};
    static char names[STEPS][8];
    VividStep steps[STEPS + 1];
    for (unsigned i = 0; i < STEPS; ++i) {
        snprintf(names[i], sizeof(names[i]), "n%u", i);
        steps[i] = (VividStep){.motion = &right, .name = names[i]};
    }
    for (unsigned count = 2; count <= STEPS; count += 20) for (unsigned to = 0; to < count; to += count - 1) {
        steps[count] = (VividStep){.motion = &down, .place = VV_STEP_LABEL, .label = names[to]};
        const VividSequence s = {.steps = steps, .count = count + 1};
        const VividPose p = vivid_sequence_pose(&s, (float)to + 0.5f);
        TINY(vivid_pose_value(&p, VV_PROP_Y, -1), 5);
        steps[count] = (VividStep){.motion = &right, .name = names[count < STEPS ? count : 0]};
    }
    const VividStep twice[] = {{.motion = &right, .name = "a"}, {.motion = &right, .name = "a"},
        {.motion = &down, .place = VV_STEP_LABEL, .label = "a"}};
    const VividPose nearest = vivid_sequence_pose(&(VividSequence){.steps = twice, .count = 3}, 1.5f);
    TINY(vivid_pose_value(&nearest, VV_PROP_Y, -1), 5);
    const VividStep later[] = {{.motion = &right}, {.motion = &down, .place = VV_STEP_LABEL, .label = "b"},
        {.name = "b"}};
    const VividPose first = vivid_sequence_pose(&(VividSequence){.steps = later, .count = 3}, 0.5f);
    TINY(vivid_pose_value(&first, VV_PROP_Y, -1), 5);
}

static void staggers(void) {
    VividStagger s = {.step = 0.05f, .start = 0.1f};
    TINY(vivid_stagger(&s, 0, 4), 0.1);
    TINY(vivid_stagger(&s, 3, 4), 0.25);
    TINY(vivid_stagger_length(&s, 4), 0.25);
    s.from = VV_FROM_LAST;
    TINY(vivid_stagger(&s, 3, 4), 0.1);
    s.from = VV_FROM_CENTER;
    TINY(vivid_stagger(&s, 0, 5), vivid_stagger(&s, 4, 5));
    TINY(vivid_stagger_value(&s, 2, 5, 10, 20), 10);
    TINY(vivid_stagger_value(&s, 0, 5, 10, 20), 20);
    s = (VividStagger){.step = 1, .columns = 3};
    TINY(vivid_stagger(&s, 4, 9), 1.4142);
    TINY(vivid_stagger_length(&s, 9), 2.8284);
    TINY(vivid_stagger_length(&s, 7), 2.2360);
    s.axis = VV_AXIS_Y;
    TINY(vivid_stagger(&s, 5, 9), 1);
    s.reversed = true;
    TINY(vivid_stagger(&s, 0, 9), 2);
    CHECK(vivid_stagger(&s, 0, 0) == 0 && vivid_stagger(NULL, 0, 4) == 0);
    TINY(vivid_stagger(&s, 0, 1), 0);

    for (unsigned from = VV_FROM_FIRST; from <= VV_FROM_CENTER; ++from)
        for (size_t total = 1; total <= 40; ++total) {
        const VividStagger grid = {.step = 0.05f, .from = (VividOrigin)from, .columns = 10};
        float least = INFINITY, most = 0;
        for (size_t i = 0; i < total; ++i) {
            least = fminf(least, vivid_stagger(&grid, i, total));
            most = fmaxf(most, vivid_stagger(&grid, i, total));
        }
        TINY(most, vivid_stagger_length(&grid, total));
        if (from == VV_FROM_LAST) TINY(vivid_stagger(&grid, total - 1, total), 0);
        else CHECK(least < 0.05f);
    }
    s = (VividStagger){.step = 0.05f, .from = VV_FROM_LAST, .columns = 10};
    TINY(vivid_stagger(&s, 0, 3), 0.1);
    TINY(vivid_stagger_length(&s, 3), 0.1);
    s.from = VV_FROM_CENTER;
    TINY(vivid_stagger(&s, 1, 3), 0);
    TINY(vivid_stagger(&s, 0, 3), 0.05);
}

static void numbered(void) {
    const VividCurve all[] = {VV_BEZIER(0.25f, 0.1f, 0.25f, 1), VV_STEPS(4), VV_SPRING(180, 12), {0}};
    for (unsigned i = 0; i < 4; ++i) { TINY(vivid_curve(all[i], 0), 0); TINY(vivid_curve(all[i], 1), 1); }
    TINY(vivid_curve(all[0], 0.5f), 0.8024);
    TINY(vivid_curve(all[1], 0.6f), 0.5);
    TINY(vivid_curve(all[3], 0.6f), vivid_ease(VV_EASE_AUTO, 0.6f));
    const VividCurve odd[] = {VV_BEZIER(NAN, INFINITY, -9, NAN), VV_STEPS(-5), VV_SPRING(NAN, NAN),
        {(VividCurveKind)77, 1, 2, 3, 4}};
    for (unsigned i = 0; i < 4; ++i)
        for (unsigned t = 0; t <= 10; ++t) CHECK(isfinite(vivid_curve(odd[i], (float)t / 10)));

    const VividTrack move = {VV_PROP_X, .from = 0, .to = 100};
    VividMotion m = {.tracks = &move, .count = 1, .duration = 1, .ease = VV_EASE_LINEAR,
        .curve = VV_BEZIER(0.25f, 0.1f, 0.25f, 1)};
    CHECK(fabsf(POSE(m, 0.5f, VV_PROP_X) - 80.24f) < 0.1f);
    m.curve = VV_SPRING(180, 12);
    TINY(vivid_motion_length(&m), 1);
    m.duration = 0;
    CHECK(vivid_motion_length(&m) > 0.5f && vivid_motion_length(&m) < 2);

    const VividKeyframe legs[] = {{.to = 10, .duration = 1, .curve = VV_STEPS(2)},
        {.to = 20, .curve = VV_SPRING(180, 12)}, {.to = 40, .duration = 1, .curve = VV_BEZIER(0, 0, 1, 1)}};
    const VividTrack path = {VV_PROP_CUSTOM + 15, .frames = legs, .count = 3};
    const VividMotion k = {.tracks = &path, .count = 1, .duration = 1, .ease = VV_EASE_IN};
    const float spring = vivid_motion_length(&k) - 2;
    CHECK(spring > 0.5f && spring < 2);
    TINY(POSE(k, 0.4f, VV_PROP_CUSTOM + 15), 0);
    TINY(POSE(k, 0.6f, VV_PROP_CUSTOM + 15), 5);
    float peak = 0;
    for (float t = 1; t < 1 + spring; t += 0.01f) peak = fmaxf(peak, POSE(k, t, VV_PROP_CUSTOM + 15));
    CHECK(peak > 20.5f);
    CHECK(fabsf(POSE(k, 1.5f + spring, VV_PROP_CUSTOM + 15) - 30) < 0.05f);

    const VividStagger s = {.step = 1, .curve = VV_STEPS(2)};
    TINY(vivid_stagger(&s, 1, 5), 0);
    TINY(vivid_stagger(&s, 3, 5), 2);
    TINY(vivid_stagger(&s, 4, 5), 4);
}

typedef struct { bool open; VividPlayer player; float x, seen, moved, curved, hidden;
    VividRect still; } State;
static const VividTrack slide = {VV_PROP_X, .from = 0, .to = 100};
static const VividMotion glide = {.tracks = &slide, .count = 1, .duration = 1, .ease = VV_EASE_LINEAR};

static void view(Vivid *ui, const void *data) {
    State *s = (State *)data;
    const VividId row = vivid_node(ui, VV_ROOT, (VividNode){.flow = VV_ROW, .gap = 10});
    VividNode n = {.key = "box", .width = 20, .height = 20};
    const VividPose pose = vivid_play(ui, vivid_key("glide"), &glide);
    s->x = vivid_pose_value(&pose, VV_PROP_X, -1);
    vivid_pose(&n, &pose);
    vivid_node(ui, row, n);
    vivid_node(ui, row, (VividNode){.key = "next", .width = 20, .height = 20});
    s->seen = vivid_visibility(ui, vivid_key("panel"), s->open, 0.5f, VV_EASE_LINEAR);
    s->moved = vivid_player_time(ui, &s->player, 1);
    s->curved = vivid_tween_curve(ui, vivid_key("curved"), s->open ? 1 : 0, 0.5f, VV_STEPS(5));
    s->hidden = vivid_visibility_curve(ui, vivid_key("hidden"), s->open, 0.5f, VV_STEPS(5));
}

static bool update(void *s, VividEvent e) { (void)s; (void)e; return false; }

static void clocks(void) {
    State s = {0};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, &s);
    CHECK(ui);
    if (!ui) return;
    CHECK(vivid_frame(ui, 300, 100, 1, 0));
    TINY(s.x, 0);
    const VividRect next = rect_of(ui, "next");
    vivid_frame(ui, 300, 100, 1, 0.5);
    TINY(s.x, 50);
    NEAR(rect_of(ui, "box").x, 50);
    NEAR(rect_of(ui, "next").x, next.x);
    s.open = true;
    vivid_frame(ui, 300, 100, 1, 0.5);
    CHECK(s.seen > 0 && s.seen < 0.01f);
    vivid_frame(ui, 300, 100, 1, 0.62);
    TINY(s.curved, 0.2);
    TINY(s.hidden, 0.2);
    TINY(s.seen, 0.24);
    s.open = false;
    vivid_frame(ui, 300, 100, 1, 0.62);
    vivid_frame(ui, 300, 100, 1, 0.87);
    TINY(s.seen, 0.12);
    vivid_frame(ui, 300, 100, 1, 2);
    TINY(s.seen, 0);
    TINY(s.x, 100);
    CHECK(!vivid_player_running(ui, &s.player, 1));
    vivid_player_play(ui, &s.player, 1);
    CHECK(vivid_player_running(ui, &s.player, 1));
    vivid_frame(ui, 300, 100, 1, 2.25);
    TINY(s.moved, 0.25);
    vivid_player_speed(ui, &s.player, 2, 1);
    vivid_frame(ui, 300, 100, 1, 2.5);
    TINY(s.moved, 0.75);
    vivid_player_reverse(ui, &s.player, 1);
    vivid_frame(ui, 300, 100, 1, 2.75);
    TINY(s.moved, 0.25);
    vivid_player_pause(ui, &s.player, 1);
    vivid_frame(ui, 300, 100, 1, 5);
    TINY(s.moved, 0.25);
    vivid_player_seek(ui, &s.player, 0.6f, 1);
    vivid_player_toggle(ui, &s.player, 1);
    vivid_frame(ui, 300, 100, 1, 9);
    TINY(s.moved, 0);
    CHECK(!vivid_player_running(ui, &s.player, 1));
    vivid_player_play(ui, &s.player, 1);
    TINY(vivid_player_time(ui, &s.player, 1), 1);
    vivid_player_stop(&s.player, 1);
    vivid_frame(ui, 300, 100, 1, 10);
    TINY(s.moved, 1);
    vivid_destroy(ui);
}

typedef struct { VividPlayer player; float x, y, at; bool played; } Endless;
static const VividTrack along = {VV_PROP_X, .from = 0, .to = 100}, around = {VV_PROP_Y, .from = 0, .to = 100};
static const VividMotion begin = {.tracks = &along, .count = 1, .duration = 1, .ease = VV_EASE_LINEAR},
    spin = {.tracks = &around, .count = 1, .duration = 1, .ease = VV_EASE_LINEAR, .loops = VV_FOREVER};
static const VividSequence forever = {.steps = (const VividStep[]){{.motion = &begin}, {.motion = &spin}},
    .count = 2};

static void endless_view(Vivid *ui, const void *data) {
    Endless *s = (Endless *)data;
    const VividPose x = s->played ? (VividPose){0} : vivid_play(ui, vivid_key("spin"), &spin);
    const VividPose y = s->played ? (VividPose){0} : vivid_play_sequence(ui, vivid_key("forever"), &forever);
    s->x = vivid_pose_value(&x, VV_PROP_Y, -1);
    s->y = vivid_pose_value(&y, VV_PROP_Y, -1);
    s->at = vivid_player_time(ui, &s->player, vivid_sequence_length(&forever));
}

static void long_runs(void) {
    Endless s = {0};
    Vivid *ui = vivid_create(&(VividApp){.view = endless_view, .update = update}, &s);
    CHECK(ui);
    if (!ui) return;
    const float length = vivid_sequence_length(&forever);
    vivid_frame(ui, 300, 100, 1, 0);
    vivid_frame(ui, 300, 100, 1, 1.25);
    TINY(s.y, 25);
    vivid_frame(ui, 300, 100, 1, 7.75);
    TINY(s.y, 75);
    CHECK(vivid_changed(ui));
    vivid_frame(ui, 300, 100, 1, 400000.25);
    const float x = s.x, y = s.y;
    TINY(x, 25);
    TINY(y, 25);
    for (unsigned i = 1; i <= 20; ++i) {
        vivid_frame(ui, 300, 100, 1, 400000.25 + i * 0.002);
        CHECK(fabsf(s.x - x - (float)i * 0.2f) < 0.01f && fabsf(s.y - y - (float)i * 0.2f) < 0.01f);
    }
    s.played = true;
    double t = 500000;
    vivid_frame(ui, 300, 100, 1, t);
    CHECK(!vivid_changed(ui));
    vivid_player_play(ui, &s.player, length);
    vivid_frame(ui, 300, 100, 1, t += 100);
    CHECK(s.at == 100 && vivid_changed(ui) && vivid_player_running(ui, &s.player, length));
    vivid_player_seek(ui, &s.player, 5000, length);
    vivid_frame(ui, 300, 100, 1, t += 1);
    CHECK(s.at == 5001);
    vivid_player_seek(ui, &s.player, INFINITY, length);
    vivid_player_seek(ui, &s.player, -5, length);
    vivid_frame(ui, 300, 100, 1, t += 3);
    CHECK(s.at == 3);
    vivid_player_reverse(ui, &s.player, length);
    vivid_frame(ui, 300, 100, 1, t += 2);
    CHECK(s.at == 1 && vivid_changed(ui));
    vivid_frame(ui, 300, 100, 1, t += 2);
    CHECK(s.at == 0 && !vivid_changed(ui) && !vivid_player_running(ui, &s.player, length));
    vivid_player_play(ui, &s.player, length);
    vivid_frame(ui, 300, 100, 1, t += 2);
    CHECK(s.at == 0 && !vivid_changed(ui));
    vivid_player_reverse(ui, &s.player, length);
    vivid_frame(ui, 300, 100, 1, t += 2);
    CHECK(s.at == 2 && vivid_changed(ui));
    vivid_player_stop(&s.player, length);
    vivid_frame(ui, 300, 100, 1, t += 2);
    CHECK(s.at == 0 && !vivid_changed(ui));
    vivid_destroy(ui);
}

int main(void) {
    curves();
    motions();
    sequences();
    endless();
    labels();
    staggers();
    numbered();
    clocks();
    long_runs();
    return REPORT("animate");
}
