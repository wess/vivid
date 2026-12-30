#include "../page.h"

static bool shown = true, folded, pulse;
static VividPlayer player;
static VividEffect effect = VV_SLIDE_UP;
static unsigned runs;
enum { SHOW = 1, FOLD, PLAY, REVERSE, SPEED, EFFECT, REPLAY, PULSE };

static const char *const effects[] = {"Fade", "Slide up", "Slide down", "Slide left", "Slide right"};

static const VividTrack across = {VV_PROP_X, .from = 0, .to = 220};
static const VividTrack down = {VV_PROP_Y, .from = 0, .to = 48};
static const VividTrack color = {VV_PROP_FILL, .from_color = {0.13f, 0.55f, 0.9f, 1},
    .to_color = {0.07f, 0.72f, 0.53f, 1}};
static const VividTrack rounder = {VV_PROP_RADIUS, .from = 6, .to = 20};
static const VividMotion steps[] = {
    {.tracks = &across, .count = 1, .duration = 0.8f, .ease = VV_EASE_IN_OUT_CUBIC},
    {.tracks = &down, .count = 1, .duration = 0.6f, .ease = VV_EASE_OUT_BOUNCE},
    {.tracks = &color, .count = 1, .duration = 0.6f},
    {.tracks = &rounder, .count = 1, .stiffness = 180, .damping = 12},
};
static const VividStep path[] = {
    {.motion = &steps[0]}, {.motion = &steps[1], .offset = -0.1f}, {.motion = &steps[2],
    .place = VV_STEP_WITH}, {.motion = &steps[3]},
};
static const VividSequence tour = {.steps = path, .count = 4};

static void tile(Vivid *ui, VividId parent, unsigned i, unsigned count) {
    const VividTheme *t = vivid_theme(ui);
    const VividStagger spread = {.step = 0.05f, .from = VV_FROM_CENTER, .columns = 6};
    Transition(.id = vivid_indexkey(vivid_key("tile"), runs * count + i), .effect = effect, .distance = 16,
               .delay = vivid_stagger(&spread, i, count), .duration = 0.4f, .ease = VV_EASE_OUT_BACK)
        vivid_node(ui, parent, (VividNode){.width = 44, .height = 32, .radius = 6, .fill = t->hover,
            .border = 1, .outline = t->border});
}

static void view(Vivid *ui, VividId parent) {
    const VividTheme *t = vivid_theme(ui);
    const float length = vivid_sequence_length(&tour);
    Section("Presence") {
        Examples() PushButton(shown ? "Hide the note" : "Show the note", .key = "show",
            .action = SHOW, .variant = VV_LIGHT);
        Presence(.key = "note", .open = shown, .effect = VV_SLIDE_DOWN)
            Paper(.border = true,
                .max_width = 360) Label("It leaves the page only after its exit has finished.",
                .size = VV_SM);
    }
    Section("Collapse") {
        Examples() PushButton(folded ? "Less" : "More", .key = "fold", .action = FOLD, .variant = VV_LIGHT);
        Collapse(.key = "details", .open = folded)
            Paper(.border = true, .max_width = 360, .gap = VV_XS) {
                Label("Release notes", .size = VV_SM, .weight = 600);
                Label("The height comes from the content, so this works for text of any length and at any width.",
                    .size = VV_SM, .dimmed = true);
            }
    }
    Section("Stagger") {
        Examples() {
            for (unsigned i = 0; i < 5; ++i)
                PushButton(effects[i], .action = EFFECT, .index = i, .size = VV_XS,
                    .variant = effect == (VividEffect)i ? VV_FILLED : VV_NEUTRAL);
            PushButton("Replay", .action = REPLAY, .size = VV_XS, .variant = VV_SUBTLE, .icon = "rotate-ccw");
        }
        Row(.gap = 8, .wrap = true, .width = 304) for (unsigned i = 0; i < 18; ++i) tile(ui, parent, i, 18);
    }
    Section("Sequence") {
        Examples() {
            const bool running = vivid_player_running(ui, &player, length);
            PushButton(running ? "Pause" : "Play", .key = "play", .action = PLAY,
                .icon = running ? "pause" : "play", .variant = VV_LIGHT);
            PushButton("Reverse", .action = REVERSE, .variant = VV_NEUTRAL);
            PushButton(player.speed == 0.25f ? "Full speed" : "Slow motion", .key = "speed", .action = SPEED,
                .variant = VV_NEUTRAL);
            Label(vivid_format(ui, "%.1f of %.1f s", (double)vivid_player_time(ui, &player, length),
                (double)length), .size = VV_SM, .dimmed = true);
        }
        Column(.height = 100, .width = 280) {
            VividNode box = {.width = 40, .height = 40, .fill = VV_COLOR(0x228be6), .radius = 6};
            const VividPose pose = vivid_sequence_pose(&tour, vivid_player_time(ui, &player, length));
            vivid_pose(&box, &pose);
            vivid_node(ui, parent, box);
        }
    }
    Section("Loop") Examples() {
        ToggleSwitch("Pulse", .checked = pulse, .action = PULSE);
        const VividMotion slow = vivid_motion_pulse();
        if (pulse) Animated(.key = "pulse", .motion = &slow) Label("Waiting for a reply", .size = VV_SM);
        else
            vivid_node(ui, parent, (VividNode){.text = "Still windows use no CPU time.",
                .font_size = 13, .ink = t->dimmed});
    }
}

static bool update(VividEvent e) {
    const float length = vivid_sequence_length(&tour);
    switch (e.action) {
        case SHOW: shown = !shown; return true;
        case FOLD: folded = !folded; return true;
        case PLAY: vivid_player_toggle(e.ui, &player, length); return true;
        case REVERSE: vivid_player_reverse(e.ui, &player, length); return true;
        case SPEED: vivid_player_speed(e.ui, &player, player.speed == 0.25f ? 1 : 0.25f, length); return true;
        case EFFECT: effect = (VividEffect)e.index; runs++; return true;
        case REPLAY: runs++; return true;
        case PULSE: pulse = e.value > 0; return true;
        default: return false;
    }
}

const Page page_motion = {"Motion", "activity", view, update};
