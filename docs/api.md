# C API reference

This page is a map of the headers. Each header explains its functions and members in comments, and they are the reference when this page is short.

[vivid.h](../include/vivid.h) includes all headers of the engine. [vivid/layout.h](../include/vivid/layout.h) adds block elements and [vivid/kit.h](../include/vivid/kit.h) adds the components, so include these where you use them.

Call everything on the UI thread, except where a header says that any thread may. Functions that take a `Vivid *` belong to one window.

## Run an app

[vivid/app.h](../include/vivid/app.h) and [vivid/window.h](../include/vivid/window.h).

| Interface | Contract |
| --- | --- |
| `VividApp` | The title, size, view and update functions, and how the window looks. Every member that you leave out has a default. |
| `VividView` | `void view(Vivid *ui, const void *state)`. Describes the state. It may run more than once for a frame. |
| `VividUpdate` | `bool update(void *state, VividEvent event)`. Returns true when the view needs another frame. |
| `vivid_run(app, state, argc, argv)` | Runs the window loop or the [headless command line](headless.md). Zero means success. |
| `vivid_open(ui, app, state)` | Opens another window with its own state, which must outlive it. |
| `vivid_window(ui, command)` | Closes, hides, raises, minimizes or drags the window, or quits the app. |
| `vivid_windows(ui, list, capacity)`, `vivid_window_active(ui)` | The open windows, the front one first, and the one with the keyboard. |
| `vivid_keep_open(ui)` | Refuses the `VV_CLOSE` or `VV_QUIT` that you are handling. |
| `vivid_window_state`, `vivid_window_display`, `vivid_displays` | Where the window is, and what screens there are. |
| `vivid_window_resize`, `vivid_window_move` | Place the window. If you call these in update, the window draws after update returns. |
| `vivid_window_decorations`, `vivid_window_decorate`, `vivid_window_inset`, `vivid_window_menu`, `vivid_window_app_id` | Who draws the title bar and the edges on Linux, and more for that system. See [Draw your own title bar](window.md#draw-your-own-title-bar). |
| `vivid_window_backdrop` | Changes what shows behind the content. |
| `vivid_window_tabs`, `vivid_window_tab_group` | Tabs on macOS. |
| `vivid_window_native(ui)` | The system's own window, for other libraries. |
| `vivid_bind`, `vivid_bind_with`, `vivid_unbind`, `vivid_shortcut`, `vivid_invoke` | Shortcuts. See [Input and state](input.md#bind-shortcuts). |
| `vivid_bindings`, `vivid_waiting`, `vivid_keyboard_layout` | Which shortcuts there are, what was typed of one, and the user's keyboard layout. |
| `vivid_backend()` | The name of the renderer that is compiled in. |

For a test or a host of your own, build frames without a window:

| Interface | Contract |
| --- | --- |
| `vivid_create(app, state)`, `vivid_destroy(ui)` | A context, or `NULL`. You keep the state alive. |
| `vivid_frame(ui, width, height, scale, time)` | Builds a frame. Width and height are at least 1, the scale is above 0 and at most 16, and the time is in seconds from a clock that never goes back. False while the view, update or a handler of the same window runs. |
| `vivid_changed`, `vivid_deadline`, `vivid_poll` | Whether a frame is wanted, when the next timer is due, and delivery of what is due. |
| `vivid_mouse`, `vivid_scroll`, `vivid_keyboard`, `vivid_text`, `vivid_compose` | Input. `vivid_pointer` and `vivid_wheel` are shorter forms, and `vivid_keystroke` and `vivid_scroll_with` take more detail. |
| `vivid_activate`, `vivid_focus` | Press or focus a visible, enabled control by its key, or by its label. |
| `vivid_tree(ui, FILE *)`, `vivid_png(ui, path)` | Write the last frame as JSON, or as a picture of at most 4,096 pixels a side. False if writing fails. |
| `vivid_stats(ui)` | Counts, memory, build time, and whether the frame reached a [limit](performance.md#know-the-limits). |

## Build a view

[vivid/node.h](../include/vivid/node.h), [vivid/layout.h](../include/vivid/layout.h), [vivid/memo.h](../include/vivid/memo.h) and [vivid/types.h](../include/vivid/types.h).

| Interface | Contract |
| --- | --- |
| `vivid_node(ui, parent, node)` | Adds a node, and copies its strings and spans. Returns `VV_NONE` if it couldn't. Children of that are left out. |
| `VV_NODE`, `VV_TEXT`, `VV_ROOT` | Shorter forms, and the parent of a node at the top. |
| `Column`, `Row`, `Text` and others, `VV_INSIDE` | See [Lay out with blocks](views.md#lay-out-with-blocks). |
| `VV_AUTO`, `VV_FILL`, `VV_FLEX(n)`, `VV_PUSH` | Lengths. See [Size a node](views.md#size-a-node). |
| `VV_COLOR(rgb)`, `VV_RGBA(rgb, alpha)`, `vivid_css`, `vivid_mix`, `vivid_contrast` | Colors, and their arithmetic. |
| `vivid_key(name)`, `vivid_subkey`, `vivid_indexkey` | Stable numbers for names, parts and rows. An empty name gives zero. |
| `vivid_copy(ui, data, bytes)`, `vivid_format(ui, format, ...)` | Memory and text that last until the next frame is built. |
| `vivid_state(ui, key, bytes, drop)` | Zeroed memory that lasts while each frame asks for it. |
| `vivid_memo`, `vivid_watch` | Keep a slow result until its version changes, and notice a changed value. |
| `vivid_provide`, `vivid_context` | Give a value to everything inside a node. |
| `vivid_rect(ui, key, &rect)` | Where a node was in the last frame. |
| `vivid_focused`, `vivid_hovered`, `vivid_pressed` | The state of a control by its name. `vivid_key_focused` and its siblings take a key. |
| `vivid_scroll_offset`, `vivid_scroll_set`, `vivid_reveal` | Read and move a scroll node that has `keep_scroll`, and bring a node into view. |
| `vivid_width`, `vivid_height`, `vivid_scale` | The size of the window in points, and its pixels for each point. |

Use a `VividId` only during the build that made it. A `VividImage` can also go out of date, so ask for it in every frame.

## Handle events

[vivid/event.h](../include/vivid/event.h) has `VividEvent`, its kinds, the keys and the modifiers. [vivid/editor.h](../include/vivid/editor.h) has the text editor behind the inputs, and [vivid/form.h](../include/vivid/form.h) has rules for them. See [Input and state](input.md) and [Forms](forms.md).

| Interface | Contract |
| --- | --- |
| `VividHandler` | `bool handler(Vivid *ui, const VividEvent *event, void *context)`. Returns true to stop the event and request a frame. |
| `VV_LISTEN(kind)` | A bit for `.listen`, so that update receives this kind from a node. |
| `vivid_emit(ui, event)` | Sends an event to update. |
| `vivid_editor(options)`, `vivid_editor_free` | Text with a selection and undo. You own it, and can free it at any time. |

## Draw

[vivid/draw.h](../include/vivid/draw.h), [vivid/text.h](../include/vivid/text.h), [vivid/motion.h](../include/vivid/motion.h) and [vivid/animate.h](../include/vivid/animate.h).

| Interface | Contract |
| --- | --- |
| `vivid_draw_quad`, `_line`, `_polyline`, `_circle`, `_arc`, `_text`, `_image` | Draw from a `VividPaint` callback, in points of the window. |
| `vivid_path()`, `vivid_draw_path` | Vector paths, with fills, gradients, dashes and line ends. `vivid_draw_fill` and `vivid_draw_stroke` are shorter forms. |
| `.measure`, `VividMeasure` | The size of what a node paints, when it depends on the width. See [Draw your own](rendering.md#draw-your-own). |
| `vivid_draw_picture` | An image with a turn, a zoom, a tint and round corners. |
| `vivid_image(ui, key, width, height, rgba, stride)` | Keeps RGBA pixels under a key. Without pixels it looks them up. `index` is zero if there are none. |
| `vivid_image_update`, `vivid_image_drop` | Replace the pixels, or forget them. |
| `vivid_fit(size, box, fit)` | Where a picture of this size lands in a box. |
| `vivid_picture_file`, `vivid_picture_data`, `vivid_svg` | Decode a picture now, on the UI thread. |
| `vivid_measure`, `vivid_text_index`, `vivid_text_caret` | The size of text, and positions in it. |
| `vivid_font`, `vivid_font_names`, `vivid_font_exists` | Add a font from memory, list the families, and look for one. |
| `vivid_font_metrics`, `vivid_text_ink` | The measures of a font, and the box that glyphs cover. |
| `vivid_spring`, `vivid_tween`, `vivid_play` | See [Motion](motion.md). |

## Work with the system

| Header | Contents |
| --- | --- |
| [vivid/system.h](../include/vivid/system.h) | Clipboard, links, file pickers, prompts, menus, the tray, the keychain, dark mode, the GPU and restart. See [Windows, menus and the clipboard](window.md). |
| [vivid/task.h](../include/vivid/task.h) | Threads, messages, timers and assets. See [Background work](background.md). |
| [vivid/video.h](../include/vivid/video.h), [vivid/capture.h](../include/vivid/capture.h), [vivid/web.h](../include/vivid/web.h) | Video frames, the screen and web pages. See [Pictures, video and web pages](media.md). |
| [vivid/update.h](../include/vivid/update.h) | New versions of your app. See [Updates](update.md). |

A function that a system can't provide returns false or `NULL`. [Platform setup](platforms.md#know-what-each-system-has) lists these.

## Use the kit

[Components](components.md) lists what these headers contain. [base.h](../include/vivid/kit/base.h) has the members that all components share.

| Area | Headers in `vivid/kit` |
| --- | --- |
| Text and controls | [text.h](../include/vivid/kit/text.h), [button.h](../include/vivid/kit/button.h), [input.h](../include/vivid/kit/input.h), [choice.h](../include/vivid/kit/choice.h), [date.h](../include/vivid/kit/date.h) |
| Layout and navigation | [surface.h](../include/vivid/kit/surface.h), [shell.h](../include/vivid/kit/shell.h), [pane.h](../include/vivid/kit/pane.h), [nav.h](../include/vivid/kit/nav.h) |
| Overlays and feedback | [overlay.h](../include/vivid/kit/overlay.h), [feedback.h](../include/vivid/kit/feedback.h), [motion.h](../include/vivid/kit/motion.h) |
| Data and content | [data.h](../include/vivid/kit/data.h), [chart.h](../include/vivid/kit/chart.h), [code.h](../include/vivid/kit/code.h), [language.h](../include/vivid/kit/language.h), [markdown.h](../include/vivid/kit/markdown.h), [parse.h](../include/vivid/kit/parse.h), [media.h](../include/vivid/kit/media.h), [ai.h](../include/vivid/kit/ai.h) |
| The whole app | [theme.h](../include/vivid/kit/theme.h), [settings.h](../include/vivid/kit/settings.h), [update.h](../include/vivid/kit/update.h), [devtools.h](../include/vivid/kit/devtools.h) |

Some components have functions beside them:

| Interface | Contract |
| --- | --- |
| `vivid_theme(ui)`, `vivid_tone(ui, color)` | The colors, sizes and spacing in use. See [Themes](themes.md). |
| `vivid_variant(ui, variant, color)` | The colors of a button of this variant, for a control of your own. |
| `Themed(theme)`, `vivid_theme_scaled` | Another theme for a part of the view. |
| `vivid_toast`, `vivid_dialog` | Show a message, or a dialog, a drawer or a question, from an event. |
| `VividRows`, `VividKeys` | Sets of selected rows and open tree nodes. You free them. |
| `vivid_reorder` | Moves an item in an array after a `VV_DROP`. |
| `vivid_panes`, `vivid_chat`, `vivid_themes` | Models for `PaneGroup`, `ChatView` and `ThemePicker`. You own them. |
| `vivid_panes_join`, `vivid_panes_rect` | Move a whole layout into another one, and find where each pane lies. |
| `vivid_code_spans`, `vivid_code_lines`, `vivid_markdown_set` | Highlighting and Markdown for views of your own. |
| `vivid_chart_axis`, `vivid_chart_value`, `vivid_chart_label` | Round steps and labels for a chart of your own. |
| `vivid_dev_log`, `vivid_dev_event`, `vivid_dev_logs`, `vivid_dev_elements` | Report to the developer tools, and read back what they know. |
