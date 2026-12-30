# Come from GPUI or Guise

Vivid covers the features of GPUI 0.2.2 and Guise 1.10.0, two UI libraries for Rust. Most components have the same name. This page lists what is called or works differently.

## Move the state

A GPUI view owns its state in an entity, and Guise adds signals to that. In Vivid, your app has one struct. The view reads it, and update changes it. A component gets its value as a member and reports a change with an event, so there is nothing to subscribe to.

| GPUI or Guise | Vivid |
| --- | --- |
| `Entity`, `Signal`, `cx.notify()` | Your own struct. Return `true` from update to draw again. |
| `cx.listener(...)`, `on_click` | `.action`, which arrives in update. A `VividHandler` handles an event at its node. |
| `actions!`, `KeyBinding` | `vivid_bind` with a number of your own, which arrives as `VV_INVOKE`. |
| `key_context` | `.scope` |
| `cx.spawn`, `background_executor` | `vivid_spawn`. See [Background work](background.md). |
| `defer`, `on_next_frame` | `vivid_post` |

## Find a component

| Guise | Vivid |
| --- | --- |
| `Button`, `Text`, `Image`, `Slider`, `Switch` | `PushButton`, `Label`, `Picture`, `ValueSlider`, `ToggleSwitch` |
| `Editor`, `Markdown` | `CodeEditor`, `MarkdownView` |
| `AIChatView`, `AIMessage`, `AIComposer`, `AISettings` | `ChatView`, `ChatMessage`, `Composer`, `ModelSettings` |
| Other names that start with `AI` | The same name without `AI` |
| `Padding`, `Align`, `Expanded`, `Flexible`, `SizedBox`, `Wrap` | `.padding`, `.align` or `.self`, `VV_FILL`, `VV_FLEX(n)`, `.width` and `.height`, `.wrap` |
| `Positioned`, `Spacer` | `.absolute` in an `Overlay`, `Space()` |

## Find an element

| GPUI | Vivid |
| --- | --- |
| `div()` | `Column` and `Row`, or `vivid_node` |
| `canvas()`, `paint_quad`, `paint_path` | `.paint` with the functions in [vivid/draw.h](../include/vivid/draw.h) |
| `request_measured_layout` | `.measure`. See [Painting](rendering.md#draw-your-own). |
| `uniform_list`, `list` | `VirtualList` |
| `anchored`, `deferred` | `.layer` |
| `with_animation` | `vivid_play`, `vivid_tween` and `vivid_spring`. See [Motion](motion.md). |
| `rem` sizes | `Themed` with `vivid_theme_scaled` |

## Expect these differences

- A child in a row or a column shrinks when there is too little room. Set `.rigid` to keep its size.
- The kit moves the colors that it works out itself to a contrast of 4.5:1. Filled buttons in light mode are slightly darker than in Guise.
- Dashes are 3.6 border widths long with gaps of 2.4. GPUI uses 2 and 1.
- A long conversation in `ChatView` always draws only the turns in view.
- Vivid doesn't check your memory use as Rust does. [Work on Vivid](develop.md) shows how to run the sanitizers.
