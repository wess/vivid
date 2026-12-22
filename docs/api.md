# C API reference

The public header is [vivid.h](../downloads/vivid.h). A context owns one view tree, one frame's draw list, and an image atlas. Call its functions from the UI thread and run native windows on the main thread.

## App and frame lifetime

| Interface | Contract |
| --- | --- |
| `VividApp` | Supplies the window title, initial logical width and height, clear color, callbacks, and optional node and instance capacities. |
| `VividView` | `void view(Vivid *ui, const void *state)`. Describe the view for the current state. |
| `VividUpdate` | `bool update(void *state, VividEvent event)`. Return true when the view needs another frame. |
| `vivid_run(app, state, argc, argv)` | Create a context, run the native loop or the headless command line, and destroy the context. Zero means success. |
| `vivid_create(app, state)` | Allocate a context or return `NULL`. The caller owns the state and keeps it alive for the context lifetime. |
| `vivid_frame(ui, width, height, scale, time)` | Build a frame with positive logical dimensions, a positive pixel scale, and time in seconds. Use a monotonic clock. A true return means a frame was built. Read the overflow flag to check its capacity. |
| `vivid_changed(ui)` | Check whether input invalidated the view or a spring wants more frames. |
| `vivid_destroy(ui)` | Release the context and its resources. Accepts `NULL`. |
| `vivid_backend()` | Return the name of the renderer compiled for the platform. |

A native application needs `vivid_run`. Use `vivid_create`, `vivid_frame`, and `vivid_destroy` for a fixture or a host that controls its own frame timing.

## View construction

| Interface | Contract |
| --- | --- |
| `VV_ROOT` | Parent ID for a top-level node. |
| `VV_NODE(ui, parent, ...)` | Create a node from `VividNode` designated initializers. |
| `VV_TEXT(ui, parent, text, ...)` | Create a label node with the supplied string and style. |
| `vivid_node(ui, parent, descriptor)` | Add a node while building the view. Descriptors and strings are copied. Returns `UINT32_MAX` if no node was added. |
| `VV_AUTO`, `VV_FILL`, `VV_FLEX(weight)` | Intrinsic size, fill, and weighted fill. |
| `vivid_key(name)` | Produce a stable numeric ID from a nonempty string. Returns zero for an empty or null name. |
| `vivid_width(ui)`, `vivid_height(ui)` | Read the current logical viewport size. |
| `VV_COLOR(rgb)`, `VV_RGBA(rgb, alpha)`, `vivid_color(rgb, alpha)` | Convert RGB literals or values into a normalized `VividColor`. |
| `vivid_image(ui, key, width, height, rgba, stride)` | Cache RGBA8 pixels and return an atlas handle. Pass zero dimensions and null pixels to look up a cached image. Check `handle.index` for success. |
| `vivid_spring(ui, key, target, response)` | Return the current value of a keyed, critically damped spring. Use a response in seconds. |

Use stable keys for actionable nodes and animated values. Keep `VividId` values inside the view build. Resolve image handles as needed because an atlas reset changes their generation.

## Input

| Interface | Contract |
| --- | --- |
| `vivid_pointer(ui, x, y, button)` | Send logical coordinates. Use `-1` for motion, `1` for left press, or `0` for release. |
| `vivid_wheel(ui, x, y, delta)` | Scroll the target under the pointer by a logical offset. |
| `vivid_keyboard(ui, key, modifiers)` | Send a `VividKeyboardKey` with a bitmask of `VividModifier` values. |
| `vivid_text(ui, utf8)` | Send a UTF-8 string to the current text box. |
| `vivid_activate(ui, key)` | Dispatch a press to a visible, enabled control. |
| `vivid_focus(ui, key)` | Move focus to a visible, enabled control. |
| `vivid_focused(ui, key)`, `vivid_hovered(ui, key)` | Query the current focus and hover state for a string key. |

Update the frame after mutating state before you send input against its next layout. See [Input and state](input.md) for the event structures and control mappings.

## Output and diagnostics

| Interface | Contract |
| --- | --- |
| `vivid_tree(ui, FILE *)` | Write the last built semantic tree as JSON. The caller owns the stream. |
| `vivid_png(ui, path)` | Draw the last built frame to a PNG. The largest supported image is 4,096 by 4,096 pixels. |
| `vivid_stats(ui)` | Return node, instance, and glyph counts, atlas bytes, a CPU allocation estimate, and the overflow flag. |

Build a frame before calling the output functions. Both return false if writing fails. For reproducible input scripts and command-line exit status handling, see [Headless tools](headless.md).
