# Input and state

Vivid finds the node that an input belongs to. Your update function receives a `VividEvent` and returns whether the view needs a redraw.

## Give nodes keys

Give each interactive node a unique `.key` and a nonzero `.action`. [Components](components.md#give-keys) take a key from their label. A key tracks the element across calls to your view function. You can reuse a numeric action and distinguish instances by `event.key`, which matches `vivid_key("my-control")`.

```c
VV_NODE(ui, parent, .key = "enabled", .action = CHANGE_ENABLED,
    .role = VV_TOGGLE, .checked = state->enabled, .text = "Enabled",
    .width = 112, .height = 34, .padding = 8,
    .fill = VV_COLOR(0x9ae1c2), .ink = VV_COLOR(0x151d28));
```

The same members work in a [C block](views.md#lay-out-with-blocks) or an optional [`.vv` file](views.md#write-a-view-in-a-vv-file). The `.vv` form of this toggle reports an error if you leave out the key.

```c
toggle(key: "enabled", action: CHANGE_ENABLED, checked: state->enabled, text: "Enabled",
    width: 112, height: 34, padding: 8,
    fill: VV_COLOR(0x9ae1c2), ink: VV_COLOR(0x151d28));
```

## Handle events

| Kind | Fields and behavior |
| --- | --- |
| `VV_PRESS` | A button or toggle activates, or a keyed element receives a press. For a toggle, `value` is the proposed checked state. |
| `VV_CHANGE` | A slider reports a value between zero and one. Components use it for [every new value](components.md#hold-the-values). |
| `VV_WHEEL` | A scroll node receives the next offset in `value`, plus the pointer position. |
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

## Know who gets an event

An event starts at the node under the pointer, or at the node with the focus. Each node offers it in this order:

1. The node's `.handler`, which sees every kind of event. The `.on` member of a component is the same thing.
2. The node's editor, if it has one.
3. Your update function, if the node has an action and the kind is `VV_PRESS`, `VV_CHANGE`, `VV_WHEEL`, `VV_TEXT_INPUT`, `VV_SUBMIT`, `VV_DISMISS`, `VV_DROP` or `VV_FILES`. For any other kind, add it to `.listen`.

The first one that returns true ends the event. Otherwise it goes on to the parent of the node, where `event.key` is the parent and `event.target` is the node where it started. A disabled node is left out.

```c
Column(.key = "canvas", .action = PAINT, .width = VV_FILL, .height = 200,
       .listen = VV_LISTEN(VV_DRAG) | VV_LISTEN(VV_POINTER_DOWN)) {}
```

To see an event before the nodes inside yours, name its kind in `.capture`. The event then arrives on its way down with `event.capture` set, and true stops it there. A palette that takes the arrow keys away from the text field in it works this way.

A key that is pressed goes to a shortcut first, and then the same way from the node with the focus. If nothing takes it, update receives `VV_KEY_DOWN` with `event.key` at zero. The arrow keys, Page Up and Page Down then scroll.

Some kinds go to every node that lists them in `.listen`, wherever it is:

| Kind | Arrives |
| --- | --- |
| `VV_KEY_BEFORE` | For each key, before shortcuts see it. True keeps it from everything else. |
| `VV_KEY_AFTER` | For each key once it is done, with the shortcut that took it in `event.action`. |
| `VV_OUTSIDE`, `VV_OUTSIDE_UP` | When the pointer is pressed or released outside the node. |
| `VV_FOCUS_LOST` | When the node with the focus went away. |

Events about the window, such as `VV_CLOSE`, `VV_RESIZE`, `VV_TIMER` and `VV_MESSAGE`, go straight to update and have no key. [vivid/event.h](../include/vivid/event.h) lists all kinds.

`VV_CLOSE` and `VV_QUIT` ask before the window or the app goes. Call `vivid_keep_open` in update to refuse, such as when a document isn't saved. If you don't refuse, the window closes, so you don't have to close it there yourself. The `value` of `VV_QUIT` is 1 when the app starts again after, because of `vivid_restart` or an update.

## Focus and hover

A press focuses a keyed control. **Tab** moves forward and **Shift+Tab** backward among visible, enabled controls. **Enter** and **Space** press a button or a toggle. The arrow keys move a slider. `vivid_focused(ui, key)` and `vivid_hovered(ui, key)` let your view show a state of its own.

| Member | Purpose |
| --- | --- |
| `.autofocus` | Takes the focus when the node first appears. |
| `.focusable` | Takes the focus without an action. |
| `.tab_index` | Lower values come first. With a negative value, Tab leaves the node out. |
| `.tab_index = VV_KEEP_FOCUS` | A press leaves the focus where it is, such as on a toolbar button beside an editor. |
| `.tab_group` | The `.tab_index` of this node places everything inside it as one unit. Inside, the indexes start over. |
| `.trap` | Keeps Tab inside this node. When it goes, the focus returns to where it was. |
| `.disabled` | Takes no input. |

`VV_FOCUS` arrives with a `value` of 1 when a node gets the focus and 0 when it loses it. The inputs of the kit send it with their action, which is how a [form](forms.md) knows that the user left a field. For a node of your own, listen for it or use a handler. Move the focus yourself with `vivid_focus(ui, key)`, once the control is in a frame.

## Close with Escape

**Escape** first cancels a drag. Then a shortcut can take it, and after that the node with the focus and its parents. If nobody did, the top layer receives `VV_DISMISS`, and then the layers below it. Dialogs, menus and popovers of the kit do this for you: a `Modal` sends `VV_DISMISS` with its action, and you clear the flag that keeps it open.

A press outside a layer sends it `VV_OUTSIDE`.

## Bind shortcuts

```c
static void shortcuts(Vivid *ui) {
    vivid_bind(ui, "cmd-s", SAVE, NULL);
    vivid_bind(ui, "cmd-k cmd-t", THEMES, NULL);
    vivid_bind(ui, "delete", REMOVE, "list && !readonly");
}
```

A shortcut sends `VV_INVOKE` with its action, like a menu item with the same action. `cmd` is Command on macOS and Control elsewhere. The other modifiers are `ctrl`, `alt`, `shift` and `super`, and `fn` with a letter or a digit on macOS. Up to four strokes make a sequence, and Vivid waits a second for the next one.

Letters of any alphabet work, such as `ctrl-ö` or `ctrl-ж`. A modifier alone counts when it is pressed and released, as in `shift shift`.

The last argument limits a shortcut to a part of the window. It names the `.scope` of a node around the focus, and understands `!`, `&&`, `||`, parentheses, and `>` for a scope inside another. A letter without a modifier doesn't fire in a text field, unless the shortcut has a scope.

When two shortcuts have the same keys, the one whose scope is closest to the focus runs first, and among equals the one that was bound last. If your update function and the handlers return false for its `VV_INVOKE`, the next one gets its turn, and in the end the key goes on as if it had no shortcut. So return true for an action that you handled, also if nothing changed on the screen. To turn a shortcut off in one place, bind its keys to `VV_NO_ACTION` there.

`vivid_bind_with` takes a few more settings. `.argument` arrives in `event.argument`, so one action can serve several keys. `.position` counts keys by their place on a US keyboard, which keeps `WASD` together on every layout:

```c
for (int i = 0; i < 9; ++i)
    vivid_bind_with(ui, (VividBinding){.keys = vivid_format(ui, "cmd-%d", i + 1), .action = SHOW_TAB, .argument = i});
```

While a sequence waits for its next stroke, `vivid_waiting(ui)` returns what was typed so far, and `vivid_bindings` lists the shortcuts that can still follow. The `VV_WAITING` event tells when that changes.

All windows share the shortcuts. Bind them once, or in your view: a shortcut that is already there isn't added again. `VV_READY` is a good moment for the first, but a [headless run](headless.md) doesn't send it. `vivid_shortcut(ui, action)` returns the text to show, such as "⌘S" or "Ctrl+S".

## Take drops and files

A node with `.drag` starts a drag of that kind once the pointer moves by four points. A node with `.accept` takes the kinds that it lists, separated by spaces, and receives `VV_DROP`. The kit has `Draggable`, `DropTarget` and `SortableList` for this.

Files from outside the app have the kind `files`. A node that accepts it receives `VV_FILES`, with one path on each line of `event.text`. Files that land elsewhere go to update without a key, so check that before you treat them as a drop on a certain place. A picker from `vivid_pick` answers with `VV_FILES` too, and its text is `NULL` if the user cancelled. A file whose name contains a line break is left out, because line breaks separate the paths.

## Edit text

Use `TextInput`, `TextArea` and the [other inputs](components.md#inputs). They select, copy, undo, and work with input methods. Pass your string in `.value` and store what `VV_CHANGE` brings in `event.text`:

```c
TextInput("Name", .value = state->name, .action = NAME);
```

For a long text, or to read the selection, create an editor with `vivid_editor`, pass it as `.editor`, and free it yourself. `VV_CHANGE` then tells you that its text is different. You can call `vivid_editor_free` at any time, also in a handler while a window still shows the editor. Stop passing it to your view from then on.

For a node that keeps its text in a way of its own, such as a terminal, set `.input`. It tells the input methods of the system about the text and the caret. Unfinished text arrives as `VV_COMPOSE` and finished text as `VV_TEXT_INPUT`:

```c
const VividInput input = {.text = s->line, .start = s->caret, .end = s->caret,
                          .caret = {s->caret_x, 0, 1, 18}};
VV_NODE(ui, parent, .key = "terminal", .label = "Terminal", .focusable = true, .input = &input,
        .handler = terminal, .context = s, .paint = grid, .paint_context = s);
```

A plain `VV_TEXTBOX` node without an editor leaves everything to you: it shows `.text` with a caret at `.caret_bytes`, and sends `VV_TEXT_INPUT` and `VV_KEY_DOWN`. KitchenSink does it this way in `examples/kitchensink/src/model.c`.

The clipboard has a [page with menus and windows](window.md#use-the-clipboard).
