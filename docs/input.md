# Input and state

Vivid hit-tests pointer events against the current view. Your update function receives a `VividEvent` and returns whether the view needs a redraw.

## Give controls IDs

Use a unique `.key` for each interactive element and a nonzero `.action` to route events. A key tracks the element across calls to your view function. You can reuse a numeric action and distinguish instances by `event.key`, which matches `vivid_key("my-control")`.

```c
VV_NODE(ui, parent, .key = "enabled", .action = CHANGE_ENABLED,
    .role = VV_TOGGLE, .checked = state->enabled, .text = "Enabled",
    .width = 112, .height = 34, .padding = 8,
    .fill = VV_COLOR(0x9ae1c2), .ink = VV_COLOR(0x151d28));
```

## Handle events

| Kind | Fields and behavior |
| --- | --- |
| `VV_PRESS` | A button or toggle activates, or a keyed element receives a press. For a toggle, `value` is the proposed checked state. |
| `VV_CHANGE` | A slider reports a value between zero and one. Pointer drags and arrow keys use the same event. |
| `VV_WHEEL` | A scroll node receives the next clamped offset in `value`, plus the pointer position. |
| `VV_TEXT_INPUT` | A focused text box receives UTF-8 in `text`. Copy it if you need it after the callback. |
| `VV_KEY_DOWN` | `keyboard` identifies the key and `modifiers` contains the shift, control, alt, and command or super flags. |

```c
static bool update(void *data, VividEvent event) {
    State *state = data;
    if (event.action != CHANGE_ENABLED || event.kind != VV_PRESS) return false;
    *state = (State){.enabled = event.value > 0};
    return true;
}
```

If the application state has more fields, copy the current state before changing one field. Return `false` for an event that leaves the view unchanged.

## Focus and hover

Pointer presses focus a keyed control. **Tab** moves forward and **Shift+Tab** moves backward among visible, enabled controls. **Enter** and **Space** activate buttons or toggles. `vivid_focused(ui, key)` and `vivid_hovered(ui, key)` let your view select a visual state. Set `.disabled = true` to skip a control during input routing.

Use `vivid_focus(ui, key)` to focus a visible control when driving a built view. On a narrow window, scroll a clipped control into view before focusing it.

## Edit text

Use `VV_TEXTBOX` with your current string in `.text`. Keep the string and caret offset in app state, then set `.caret_bytes` to the caret's byte position. Handle insertion, deletion, and movement in the reducer. Advance over UTF-8 continuation bytes when you move the caret so each edit ends at a code-point boundary.

KitchenSink implements bounded insertion, Backspace, Delete, Home, End, and arrow movement in `examples/kitchensink/src/model.c`. The base library provides event routing and caret rendering for this model.
