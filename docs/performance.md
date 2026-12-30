# Performance

Vivid builds your whole view for each frame, and builds a frame only when something changed. This page explains what costs time and memory, which limits there are, and how to measure your own view.

## Know when a frame is built

A window asks for a frame after input that your update handled, a message, a due timer, an animation or a new size. Between frames, the loop waits for the system and uses no CPU time. These keep a window busy:

- A spinner, a pulse or a motion that loops. See [Motion](motion.md#know-what-a-frame-costs).
- A view that calls `vivid_animate` in every frame.
- An update that returns true for events that change nothing.

A blinking caret needs two frames a second, and stops blinking ten seconds after the last edit. In a window without the keyboard it is hidden. A hidden or minimized window isn't drawn, and neither is one that the system reports as covered. When a window is hidden or minimized, Vivid also gives back most of its graphics memory. The window draws again as soon as it shows.

## Keep a view cheap

Your view can run many times a second, so keep files, sorting and parsing out of it.

`vivid_memo` keeps the result of slow work until its version changes:

```c
static void total(void *result, const void *context) {
    const State *state = context;
    for (size_t i = 0; i < state->count; ++i) *(double *)result += state->prices[i];
}

const double *sum = vivid_memo(ui, vivid_key("sum"), state->revision, sizeof(*sum), total, state, NULL);
if (sum) Label(vivid_format(ui, "Total: %.2f", *sum));
```

Count your changes for a version, or make one from the data with `vivid_hash`. The last argument frees what the result holds. For work that takes longer than a frame, use [`vivid_asset`](background.md#load-something-for-a-view).

Long lists build only the rows on the screen with `VirtualList`, `TableView` or `TreeView`:

```c
static void row(Vivid *ui, VividId parent, size_t index, void *data) {
    const State *state = data;
    Label(state->names[index], .size = VV_SM);
}

VirtualList(.key = "files", .label = "Files", .count = state->count, .row = row, .data = state,
            .row_height = 32, .height = 400, .action = PICK);
```

Its cost doesn't depend on the number of rows. If rows differ in height, set `.varied`, and Vivid measures each one as it appears.

Vivid keeps shaped text, drawn paths, pictures and highlighted code between frames by itself. It writes glyphs and small pictures into a shared texture, and draws neighbors that use the same texture in one call.

## Know the limits

| Limit | Value | When it is reached |
| --- | --- | --- |
| Nodes in a frame | 65,536, or `VividApp.nodes` | The rest of the frame has no more nodes. |
| Shapes, glyphs and pictures in a frame | 262,144, or `VividApp.instances` | The rest isn't drawn. |
| Nested nodes | 128 | Deeper nodes are left out. |
| Texture for glyphs and small pictures | From 512 to 4,096 pixels on a side | Vivid clears it and adds what the next frame uses. |
| Pictures that aren't on the screen | 96 MB | The oldest ones go first, and load again when they are needed. |
| Side of a picture | 8,192 pixels | It isn't shown. |
| Text of an editor | 64 MB, or its `.limit` | The edit is refused or cut. |
| Undo history of an editor | 10,000 steps or 32 MB | The oldest steps go. |

A lower `nodes` or `instances` is a budget for small apps. When a frame reaches one of the first three, `vivid_stats(ui).overflow` is true, a window says so once on standard error, and a headless run fails with exit code 1. Pictures that a recent frame has drawn are never dropped, so many large ones on one page can take more than 96 MB.

Memory for a frame grows with the largest view. Vivid frees it after 120 frames in a row that need less than a quarter of it.

## Know the size

An app contains only the parts of Vivid that it uses, because the linker removes the rest. On macOS with arm64, built with `-O2` and stripped, the counter from the [tutorial](tutorial.md) has 355 KB, and the gallery with every component has 3 MB.

## Measure a view

A headless run times the construction of frames, without the GPU:

```sh
./build/release/Counter --press increment --bench 2000
```

It prints the time for each frame and the number of nodes and instances. Drive the view to its busiest state first with the other [options](headless.md). Compare numbers from the same machine and the same build.

In your app, `vivid_stats(ui)` has the same counts, the seconds that the last frame took in `build_time`, and the memory that Vivid holds in `cpu_bytes`. The memory of the system and the GPU isn't part of that.

The developer tools show the elements of a window, their boxes, the time of each frame and problems such as text that is hard to read. Open them from a shortcut in your debug build:

```c
if (event.action == INSPECT) vivid_devtools_open(event.ui, (VividDevTools){.tab = VV_DEV_TIMELINES});
```

`VV_DEV_MEASURE` reports how long a block takes, and `vivid_dev_log` adds a line to the logs. `vivid_dev_audit` returns the problems without a window for it, so a test can check that there are none.
