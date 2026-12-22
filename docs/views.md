# Views and layout

A view describes a tree for the current state. Use ordinary C functions to build reusable sections, and use the macros to initialize node descriptors without a separate builder object.

## Add a node

```c
VividId panel = VV_NODE(ui, VV_ROOT, .width = VV_FILL,
    .height = VV_FILL, .padding = 18, .gap = 10);
VV_TEXT(ui, panel, "Settings", .font_size = 23,
    .bold = true, .ink = VV_COLOR(0xf4f0e2));
```

`VV_NODE` passes a compound literal to `vivid_node`. `VV_TEXT` supplies `VV_LABEL` and the text for you. To create a button or text field, use `VV_NODE` with `.text` and the appropriate `.role`.

Add a parent before its children. Use its ID for the rest of the current view build. Node IDs are ephemeral. Stable string keys identify interactive elements across builds.

## Size a node

| Value | Meaning |
| --- | --- |
| `VV_AUTO` or zero | Measure using the text, children, padding, and gaps. |
| Positive number | Use that many logical points. |
| `VV_FILL` | Use the available space. Siblings on the main axis split free space by weight. |
| `VV_FLEX(n)` | Use a relative share of free space. `VV_FLEX(2)` gets twice the share of `VV_FILL`. |
| `.width_fraction = .5f` | Use half the inner width of the parent. |

The pixel scale affects rendering. Views and pointer events use logical points. Query the current frame size with `vivid_width(ui)` and `vivid_height(ui)` when you need a breakpoint.

## Choose a flow

| Flow | Placement |
| --- | --- |
| `VV_COLUMN` | Stack children vertically. Also the default. |
| `VV_ROW` | Place children left to right. |
| `VV_GRID` | Arrange children into equal-width columns using `.columns`, with row heights set by their tallest measured child. |
| `VV_OVERLAY` | Stack children across the same inner rectangle in insertion order. |

Use `.align` for the cross axis and `.justify` for extra space on the main axis. Alignment values are `VV_START`, `VV_CENTER`, `VV_ALIGN_END`, and `VV_STRETCH`. Use padding inside a container and gaps between its flowing children.

Absolute children use `.absolute = true` and position themselves relative to the parent's padded origin. `.x_fraction` is a proportion of the available horizontal travel after subtracting the child's width. This is useful for positioning a slider thumb.

## Clip and scroll

Set `.clip = true` to clip descendant drawing and pointer hits to the node's rectangular bounds. `VV_SCROLL` also clips. Create it with a stable key and an action, then set `.scroll` to an offset held in your state. A wheel event sends the new offset in `event.value`. Apply it on the next view build.

```c
VividId viewport = VV_NODE(ui, parent, .role = VV_SCROLL,
    .key = "gallery", .action = SCROLL_GALLERY, .scroll = state->offset,
    .width = VV_FILL, .height = VV_FILL, .gap = 12);
```

Keep transitions and callbacks outside layout. A view may run twice to recover a full atlas, so it should be safe to repeat for the same state.
