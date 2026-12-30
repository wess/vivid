# Motion

Vivid moves things by building the view again at the next frame. You ask for an animated value while you build, and Vivid keeps asking for frames until the value rests. A window where nothing moves draws nothing.

## Follow a target

Use a spring for a value that follows your state. Give it a nonzero key, the target, and a response in seconds.

```c
float position = vivid_spring(ui, vivid_key("drawer"), state->open ? 1.0f : 0.0f, 0.22f);
VV_NODE(ui, parent, .absolute = true,
    .x_fraction = position, .width = 42, .height = 22,
    .radius = 11, .fill = VV_COLOR(0x9ae1c2));
```

The first call starts at the target, so nothing moves when a window opens. A later change of target keeps the current value and speed. A key that no frame asks for starts over the next time you use it.

| Function | Movement |
| --- | --- |
| `vivid_spring(ui, key, target, response)` | A spring that doesn't overshoot. |
| `vivid_bounce(ui, key, target, response, damping)` | A spring with bounce. A damping of 1 doesn't overshoot. |
| `vivid_tween(ui, key, target, duration, ease)` | From the last target to the new one in a fixed time. |
| `vivid_tween_color(ui, key, target, duration)` | The same for a color. |
| `vivid_enter(ui, key, duration, ease)` | Progress from 0 to 1 since the key first appeared. |
| `vivid_cycle(ui, period)` | Repeating progress from 0 to 1. It asks for at most 60 frames a second. |

`VividEase` names the curves, such as `VV_EASE_LINEAR`, `VV_EASE_IN_OUT_CUBIC` and `VV_EASE_OUT_BOUNCE`. Zero means `VV_EASE_OUT`. For a curve with numbers of your own, set `.curve` on a container, a motion or a keyframe, or call `vivid_tween_curve` and `vivid_enter_curve`. It takes `VV_BEZIER(x1, y1, x2, y2)`, `VV_STEPS(count)` or `VV_SPRING(stiffness, damping)`. To shape a value of your own, call `vivid_ease`, `vivid_bezier` or `vivid_steps` with a progress from 0 to 1.

`vivid_animate(ui)` has no curve. It only asks for another frame, for motion that you calculate yourself from `vivid_time(ui)`. When you know the next moment that matters, `vivid_animate_at(ui, time)` waits until then.

## Show and hide

These containers from the kit animate their children. Give each a key when several share a parent.

```c
PushButton(state->open ? "Hide" : "Show", .key = "show", .action = SHOW);
Presence(.key = "note", .open = state->open, .effect = VV_SLIDE_DOWN)
    Label("Saved a minute ago");
Collapse(.key = "details", .open = state->open) {
    Label("The height comes from the content.");
}
```

| Container | Movement |
| --- | --- |
| `Transition` | An entrance, once, when it first appears. Takes 0.2 seconds. |
| `Presence` | An entrance and an exit, as `.open` changes. Takes 0.18 seconds. |
| `Collapse` | Opens and closes by its height. Takes 0.18 seconds. |
| `Animated` | A motion or a sequence that you describe. |

`Presence` and `Collapse` build their children until the exit has finished. Keep the data that the children show until then. A change of mind halfway turns around from the current position. With an `.action`, a container sends `VV_CHANGE` when its motion starts and when it ends.

`VividEffect` is `VV_FADE`, `VV_SLIDE_UP`, `VV_SLIDE_DOWN`, `VV_SLIDE_LEFT` or `VV_SLIDE_RIGHT`. For an exit in a container of your own, build it while `vivid_visibility(ui, key, open, duration, ease)` is above zero, and use the value as opacity.

## Describe a motion

A `VividMotion` is plain data. Each track moves one property, either from one value to another or through keyframes. All times are in seconds.

```c
static const VividKeyframe hops[] = {
    {.to = -24, .ease = VV_EASE_OUT_CUBIC},
    {.to = 0, .ease = VV_EASE_OUT_BOUNCE, .duration = 0.4f},
};
static const VividTrack tracks[] = {
    {VV_PROP_Y, .frames = hops, .count = 2},
    {VV_PROP_FILL, .from_color = {0.1f, 0.5f, 0.9f, 1}, .to_color = {0.1f, 0.7f, 0.5f, 1}},
};
static const VividMotion hop = {.tracks = tracks, .count = 2, .duration = 0.6f};

VividNode ball = {.width = 32, .height = 32, .radius = 16};
VividPose pose = vivid_play(ui, vivid_key("ball"), &hop);
vivid_pose(&ball, &pose);
vivid_node(ui, parent, ball);
```

`vivid_play` runs once, from the first frame that asks for its key. A keyframe without a duration shares what is left of the motion's duration with the others.

| Member | Effect |
| --- | --- |
| `duration`, `delay`, `end_delay` | 0.3, 0 and 0 seconds by default. The delay holds the first pose, and `end_delay` the last one. |
| `ease`, `steps` | A curve, or jumps between a number of positions. |
| `stiffness`, `damping` | A spring in place of the duration and the curve. |
| `loops`, `alternate`, `reversed` | How often it runs, and in which direction. `VV_FOREVER` never ends. |
| `travel` | Multiplies x and y, so one motion can move by different distances. |

`vivid_pose` writes positions, sizes, margins, padding, radius, border, gap, font size, opacity, rotation and colors into a node. `VV_PROP_X` and `VV_PROP_Y` move a node without moving its siblings. Vivid has no scaling of a node, so read `VV_PROP_SCALE` and the custom values with `vivid_pose_value`.

## Combine motions

A `VividSequence` puts several motions on one clock. A step starts after everything before it, or `VV_STEP_WITH` the last step, `VV_STEP_AT` a time, or at a named step with `VV_STEP_LABEL`. Its `offset` moves the start, and may be negative.

```c
static const VividTrack rise = {VV_PROP_Y, .from = 12, .to = 0};
static const VividTrack show = {VV_PROP_OPACITY, .from = 0, .to = 1};
static const VividMotion moves[] = {
    {.tracks = &show, .count = 1, .duration = 0.4f},
    {.tracks = &rise, .count = 1, .stiffness = 180, .damping = 16},
};
static const VividStep steps[] = {{.motion = &moves[0]}, {.motion = &moves[1], .place = VV_STEP_WITH}};
static const VividSequence intro = {.steps = steps, .count = 2};

Animated(.key = "intro", .sequence = &intro) Label("Welcome");
```

To play, pause, reverse or scrub, keep a `VividPlayer` in your state. Change it with the `vivid_player_*` functions in your update, and pass it to `Animated` or read `vivid_player_time` in your view. These functions take the length from `vivid_motion_length` or `vivid_sequence_length`. With a step that loops with `VV_FOREVER`, the sequence never ends and its length is `INFINITY`. The step after it starts when its first pass is over.

`vivid_stagger` spreads one motion over a list or a grid by giving each item its own delay.

```c
const VividStagger spread = {.step = 0.05f, .from = VV_FROM_CENTER};
for (unsigned i = 0; i < 6; ++i)
    Transition(.id = vivid_indexkey(vivid_key("tile"), i), .effect = VV_SLIDE_UP,
               .delay = vivid_stagger(&spread, i, 6))
        Badge(vivid_format(ui, "Tile %u", i + 1));
```

## Respect reduced motion

When the system asks for less motion, `vivid_reduced_motion(ui)` is true and Vivid already does the following:

- Springs, bounces and tweens jump to their targets, and `vivid_enter` returns 1.
- `Presence` and `Collapse` open and close at once.
- A motion goes to its last pose. One that loops forever rests on its first pose.
- `vivid_cycle` returns 0.
- Animated pictures show their first frame.

Check the value yourself when you calculate motion from `vivid_time`. A `VividPlayer` keeps running, because the user started it.

## Know what a frame costs

Motion builds the whole view again for each frame. A spinner or a loop that never ends keeps the window drawing for as long as it is on the screen. Show one only while something happens. [Performance](performance.md) explains how to measure a view, and `vivid_stats(ui).frames` counts the frames so far.

A hidden or minimized window doesn't draw, so its motion waits. Time keeps going, and the next frame shows where the motion is by then. In a test or a headless program, you pass the time to `vivid_frame`, so a motion takes the same steps on each run.
