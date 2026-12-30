#include "../check.h"
#include <vivid/kit.h>

typedef struct { bool open, wide, late, tell; VividPlayer player; } State;
enum { ENTERED = 1, SHOWN, FOLDED, MOVED };
static float news[5][8];
static unsigned heard[5];

static const VividTrack slide = {VV_PROP_X, .from = 0, .to = 40};
static const VividMotion glide = {.tracks = &slide, .count = 1, .duration = 1, .ease = VV_EASE_LINEAR};

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    Column(.width = 300, .align = VV_STRETCH) {
        Transition(.key = "in", .action = s->tell ? ENTERED : 0, .effect = VV_SLIDE_UP, .distance = 10,
            .duration = 1, .ease = VV_EASE_LINEAR)
            VV_NODE(ui, parent, .key = "first", .width = 20, .height = 20);
        Presence(.key = "panel", .action = s->tell ? SHOWN : 0, .open = s->open, .effect = VV_SLIDE_LEFT,
            .distance = 10, .duration = 1, .ease = VV_EASE_LINEAR)
            VV_NODE(ui, parent, .key = "body", .width = 20, .height = 20);
        Collapse(.key = "fold", .action = s->tell ? FOLDED : 0, .open = s->open, .duration = 1,
            .ease = VV_EASE_LINEAR)
            VV_NODE(ui, parent, .key = "text", .height = s->wide ? 200 : 100);
        VV_NODE(ui, parent, .key = "after", .height = 10);
        Animated(.key = "moved", .action = s->tell ? MOVED : 0, .motion = &glide, .player = &s->player)
            VV_NODE(ui, parent, .key = "box", .width = 20, .height = 20);
    }
}

static bool update(void *s, VividEvent e) {
    (void)s;
    if (e.kind != VV_CHANGE || e.action > MOVED || heard[e.action] >= 8) return false;
    news[e.action][heard[e.action]++] = e.value;
    return false;
}

static void at(Vivid *ui, double time) { CHECK(vivid_frame(ui, 400, 500, 1, time)); }

static void curvy(Vivid *ui, const void *data) {
    const State *s = data;
    Column(.width = 300, .align = VV_STRETCH) {
        Transition(.key = "in", .effect = VV_SLIDE_UP, .distance = 10, .duration = 1, .curve = VV_STEPS(2))
            VV_NODE(ui, parent, .key = "first", .width = 20, .height = 20);
        Presence(.key = "panel", .open = s->open, .effect = VV_SLIDE_LEFT, .distance = 100,
            .curve = VV_SPRING(180, 8))
            VV_NODE(ui, parent, .key = "body", .width = 20, .height = 20);
        Collapse(.key = "fold", .open = s->open, .curve = VV_SPRING(180, 8))
            VV_NODE(ui, parent, .key = "text", .height = 100);
    }
}

static void curves(void) {
    State s = {0};
    Vivid *ui = vivid_create(&(VividApp){.view = curvy, .update = update}, &s);
    at(ui, 0);
    at(ui, 0.4);
    NEAR(rect_of(ui, "first").y, 10);
    at(ui, 0.6);
    NEAR(rect_of(ui, "first").y, 5);
    at(ui, 2);
    s.open = true;
    at(ui, 2);
    float lowest = 0, highest = 0;
    for (double t = 2; t < 5; t += 0.02) {
        at(ui, t);
        lowest = fminf(lowest, rect_of(ui, "body").x);
        highest = fmaxf(highest, rect_of(ui, "fold").h);
    }
    CHECK(lowest < -5 && highest > 105);
    NEAR(rect_of(ui, "body").x, 0);
    NEAR(rect_of(ui, "fold").h, 100);
    CHECK(!vivid_changed(ui));
    s.open = false;
    at(ui, 5);
    bool gone = false, back = false;
    for (double t = 5; t < 8; t += 0.02) {
        at(ui, t);
        const bool there = rect_of(ui, "text").w >= 0;
        gone |= !there;
        back |= gone && there;
    }
    CHECK(gone && !back);
    vivid_destroy(ui);
}

static void events(void) {
    State s = {.tell = true};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, &s);
    at(ui, 0);
    at(ui, 0.5);
    CHECK(!heard[ENTERED] && !heard[SHOWN] && !heard[FOLDED] && !heard[MOVED]);
    at(ui, 1.1);
    at(ui, 1.2);
    CHECK(heard[ENTERED] == 1 && news[ENTERED][0] == 1);
    s.open = true;
    at(ui, 2);
    at(ui, 2.5);
    CHECK(!heard[SHOWN] && !heard[FOLDED]);
    at(ui, 3.1);
    at(ui, 3.2);
    CHECK(heard[SHOWN] == 1 && news[SHOWN][0] == 1 && heard[FOLDED] == 1 && news[FOLDED][0] == 1);
    s.open = false;
    at(ui, 4);
    at(ui, 4.5);
    CHECK(heard[SHOWN] == 1);
    at(ui, 5.1);
    CHECK(heard[SHOWN] == 2 && news[SHOWN][1] == 0 && heard[FOLDED] == 2 && news[FOLDED][1] == 0);
    vivid_player_play(ui, &s.player, 1);
    at(ui, 5.2);
    at(ui, 5.5);
    CHECK(heard[MOVED] == 1 && news[MOVED][0] == 0);
    vivid_player_pause(ui, &s.player, 1);
    at(ui, 5.8);
    vivid_player_play(ui, &s.player, 1);
    at(ui, 6);
    CHECK(heard[MOVED] == 1);
    at(ui, 8);
    at(ui, 9);
    CHECK(heard[MOVED] == 2 && news[MOVED][1] == 1);
    CHECK(!vivid_changed(ui));
    vivid_destroy(ui);
}

static const VividMotion spin = {.tracks = &slide, .count = 1, .duration = 1,
    .ease = VV_EASE_LINEAR, .loops = VV_FOREVER};
static const VividSequence endless = {.steps = &(VividStep){.motion = &spin}, .count = 1};

static void endless_view(Vivid *ui, const void *data) {
    const State *s = data;
    Animated(.key = "own", .sequence = &endless) VV_NODE(ui, parent, .key = "free",
        .width = 20, .height = 20);
    Animated(.key = "moved", .action = MOVED, .sequence = &endless, .player = &s->player) VV_NODE(ui, parent,
        .key = "box", .width = 20, .height = 20);
}

static void forever(void) {
    State s = {0};
    Vivid *ui = vivid_create(&(VividApp){.view = endless_view, .update = update}, &s);
    memset(heard, 0, sizeof(heard));
    at(ui, 0);
    vivid_player_play(ui, &s.player, vivid_sequence_length(&endless));
    at(ui, 0.25);
    NEAR(rect_of(ui, "box").x, 10);
    at(ui, 10.5);
    NEAR(rect_of(ui, "box").x, 20);
    NEAR(rect_of(ui, "free").x, 20);
    for (int i = 0; i <= 10; ++i) {
        at(ui, 400000.25 + i * 0.004);
        CHECK(fabsf(rect_of(ui, "box").x - 10 - (float)i * 0.16f) < 0.03f);
        CHECK(fabsf(rect_of(ui, "free").x - 10 - (float)i * 0.16f) < 0.03f);
    }
    CHECK(heard[MOVED] == 1 && news[MOVED][0] == 0 && vivid_changed(ui));
    vivid_destroy(ui);
}

int main(void) {
    curves();
    events();
    forever();
    State s = {0};
    Vivid *ui = vivid_create(&(VividApp){.view = view, .update = update}, &s);
    at(ui, 0);
    NEAR(rect_of(ui, "first").y, 10);
    CHECK(rect_of(ui, "body").w < 0 && rect_of(ui, "text").w < 0);
    NEAR(rect_of(ui, "after").y, 20);
    at(ui, 0.5);
    NEAR(rect_of(ui, "first").y, 5);
    at(ui, 2);
    NEAR(rect_of(ui, "first").y, 0);
    CHECK(!vivid_changed(ui) && isinf(vivid_deadline(ui)));

    s.open = true;
    at(ui, 2);
    CHECK(vivid_changed(ui));
    at(ui, 2.5);
    NEAR(rect_of(ui, "body").x, 5);
    NEAR(rect_of(ui, "fold").h, 50);
    NEAR(rect_of(ui, "text").h, 100);
    at(ui, 3.5);
    NEAR(rect_of(ui, "body").x, 0);
    NEAR(rect_of(ui, "fold").h, 100);
    CHECK(!vivid_changed(ui));
    s.wide = true;
    at(ui, 3.6);
    NEAR(rect_of(ui, "fold").h, 200);

    s.open = false;
    at(ui, 4);
    at(ui, 4.25);
    NEAR(rect_of(ui, "body").x, 2.5);
    NEAR(rect_of(ui, "fold").h, 150);
    s.open = true;
    at(ui, 4.25);
    at(ui, 4.75);
    NEAR(rect_of(ui, "fold").h, 175);
    s.open = false;
    at(ui, 5);
    at(ui, 7);
    at(ui, 7.1);
    CHECK(rect_of(ui, "body").w < 0 && rect_of(ui, "text").w < 0);
    CHECK(!vivid_changed(ui));

    NEAR(rect_of(ui, "box").x, 0);
    vivid_player_play(ui, &s.player, vivid_motion_length(&glide));
    at(ui, 7.6);
    NEAR(rect_of(ui, "box").x, 20);
    at(ui, 9);
    NEAR(rect_of(ui, "box").x, 40);
    CHECK(!vivid_changed(ui));
    vivid_destroy(ui);
    return REPORT("Motion kit");
}
