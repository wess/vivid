# Components

The kit is a set of ready components on top of Vivid's nodes: buttons, inputs, dialogs, lists, charts, editors and more. They follow a [theme](themes.md), work from the keyboard, and scale with the text. This page explains what they have in common, and then lists all of them.

## Use a component

Include `<vivid/kit.h>`, or one area such as `<vivid/kit/button.h>`. A component is a macro that takes members by name, and a block for its children.

```c
Card(.width = 320) {
    Title("Storage", .order = 4);
    Progress(.value = 72, .label = "72 percent used");
    Group(.justify = VV_ALIGN_END) {
        PushButton("Clean up", .icon = "trash-2", .action = CLEAN, .size = VV_XS);
    }
}
```

Many take their main text as the first argument. Pass `NULL` there to leave it out. Every member that you leave out is zero, and zero always means the default. The headers in `include/vivid/kit` state each default next to its member.

There are three ways to write the same component:

| Form | Example |
| --- | --- |
| Macro, in a C block | `PushButton("Save", .action = SAVE);` |
| Element, in a [`.vv` file](views.md#write-a-view-in-a-vv-file) | `pushbutton("Save", action: SAVE);` |
| Function, which returns the node | `vivid_pushbutton(ui, parent, (VividPushButton){.label = "Save", .action = SAVE});` |

Every component has these members: `key`, `id`, `width`, `height`, `min_width`, `max_width`, `min_height`, `max_height`, `grow`, `margin`, `self`, `rigid`, `tooltip`, `tab_index` and `alt`. They mean the same as on a [node](views.md#size-a-node).

## Hold the values

Your app holds the values: the text, the selection, whether a dialog is open. The component shows what you pass, and sends an event when the user wants something else. Nothing changes until your update stores it.

```c
static void view(Vivid *ui, const void *data) {
    const State *state = data;
    Stack(.width = 300) {
        ToggleSwitch("Wi-Fi", .checked = state->wifi, .action = WIFI);
        Select("Color", .options = colors, .count = 3, .selected = state->color, .action = COLOR);
    }
}

static bool update(void *data, VividEvent event) {
    State *state = data;
    if (event.kind != VV_CHANGE) return false;
    switch (event.action) {
        case WIFI: state->wifi = event.value > 0; return true;
        case COLOR: state->color = event.index; return true;
        default: return false;
    }
}
```

| Member | Purpose |
| --- | --- |
| `action` | A number of your own. Without one, your update doesn't hear from the component. |
| `index` | Copied to the event, such as the position of a row. |
| `on`, `context` | A handler that sees the event first, and stops it by returning true. The context must outlive the frame. |
| `disabled` | Takes no input, and draws faded. |

| Event | Meaning | Read |
| --- | --- | --- |
| `VV_PRESS` | A button or a row was pressed. | `index`, and `modifiers`, `clicks` and `button` for how |
| `VV_CHANGE` | There is a new value. | `value` for a number or an on and off state, `index` for a position, `text` for text |
| `VV_SUBMIT` | Enter, or the end of an input. | `text` |
| `VV_DISMISS` | Something wants to close. | |
| `VV_INVOKE` | A menu item or a command was chosen, with its own action. | |
| `VV_FOCUS` | An input got or lost the focus. | `value` is 1 or 0 |

Text in an event is only valid during the call, so copy it. Some components add a value of their own in `data`, which the header describes. A slider, for example, has a `double` there.

A choice from a list counts from zero. `VV_NO_OPTION`, which is -1, means that nothing is selected. Set it yourself, because zero selects the first option.

## Give keys

Vivid finds a component again in the next frame by its key. A component without a key takes one from its label and the nearest parent that has a key. That is enough until two controls share a label, or a label changes with the state:

```c
for (size_t i = 0; i < state->count; ++i)
    Row(.id = vivid_indexkey(vivid_key("file"), i), .gap = 8) {
        Label(state->names[i]);
        PushButton("Open", .action = OPEN, .index = i);
    }
PushButton(state->playing ? "Pause" : "Play", .key = "play", .action = PLAY);
```

Use `.key` for a name and `.id` for a number, such as one from a database. Two controls with the same key share their focus, their open list and their animation. The developer tools report them.

## Choose colors and sizes

| Member | Values |
| --- | --- |
| `color` | A tone such as `VV_ACCENT`, `VV_DANGER` or `VV_TEAL`, or a fixed color. See [Themes](themes.md#use-tones-and-scales). |
| `variant` | `VV_FILLED`, `VV_LIGHT`, `VV_OUTLINE`, `VV_SUBTLE`, `VV_NEUTRAL`, `VV_TRANSPARENT`, `VV_WHITE`. |
| `size`, `radius`, `gap`, `padding` | `VV_XS` to `VV_XL`, and `VV_SCALE_NONE` or `VV_SCALE_FULL`. |

In a `.vv` file, write `color: danger`, `variant: light` and `size: xs`.

## Name controls for assistive technology

A label that shows is also the name of the control. Give a name to everything that shows none, such as an icon button or a chart: `.label` where the component has one, and `.alt` elsewhere. An input takes its name from `.label` too, or from `.alt` when it should show none.

The names and roles are in the [tree](headless.md) of a headless run. Vivid doesn't connect them to the screen reader of the system yet.

## Pass data

Arrays of options, tabs and menu items may be local to your view, because a component copies what it needs. Pointers that a component uses later must outlive the frame. These are an editor, a selection, and the `data` of a callback. When a handler needs a value of your view, copy it with `vivid_copy`, which lasts until the next frame:

```c
const Job *job = vivid_copy(ui, &(Job){.row = row, .size = size}, sizeof(Job));
PushButton("Remove", .on = removed, .context = (void *)job);
```

## Read what the larger components send

A position is always the one in your data, whatever the order on screen.

| Component | Event | Meaning | Values |
| --- | --- | --- | --- |
| `TabBar` | `VV_CHANGE`, `VV_DISMISS` | Show a tab, and close one. | `index` |
| | `VV_DROP` | A tab moved. | Old position in `index`, new one in `value` |
| | `VV_PRESS`, `VV_MENU` | The add button, and a secondary click on a tab. | `index` for the click |
| `DataView` | `VV_CHANGE`, `VV_SUBMIT` | An item was selected, and Enter or a double click. | `index` |
| `TableView` | `VV_CHANGE` | The selection changed. | Row in `index`, selection in `data` |
| | `VV_SUBMIT`, `VV_MENU` | Enter or a double click, and a secondary click. | Row in `index` |
| | `VV_PRESS` | A header changed the order. | Column in `index`, sort in `value` |
| | `VV_DRAG` | A column was resized. | Column in `index`, width in `value` |
| `TreeView` | `VV_CHANGE`, `VV_SUBMIT`, `VV_MENU` | A node was selected, opened or clicked for its menu. | Id in `index`, label in `text` |
| | `VV_PRESS` | A branch opened or closed. | Id in `index`, 1 or 0 in `value` |
| `SortableList` | `VV_DROP` | A row moved, by dragging or with Alt and an arrow key. | Old position in `index`, new one in `value` |
| `PaneGroup` | `VV_CHANGE` | An item was selected. | Item in `index` |
| | `VV_DISMISS` | An item wants to close. Call `vivid_panes_close` to agree. | Item in `index` |
| | `VV_PRESS`, `VV_FOCUS` | The add button, and another pane with the focus. | Pane in `index` |
| | `VV_MENU` | A secondary click on a tab, which selects it first. | Item in `index` |
| | `VV_DROP` | With `.tear_off`, a tab was dragged out and has left the layout. | Item in `index` |
| | `VV_DRAG` | A tab or a divider moved. Save the layout now. | 1 in `value` for a divider |

In a row of tabs of a `PaneGroup`, the arrow keys select. Alt with an arrow moves the tab along the row, and Alt and Shift move it to the pane on that side or split off a new one. Only the items on screen are built, so keep what a hidden one has to remember in your application.

## Text and buttons

| Component | Purpose |
| --- | --- |
| `Label`, `Title` | Text, and a heading from order 1 to 6. |
| `Anchor` | A link. It opens its `.url` unless a handler stops it. |
| `Badge`, `Mark`, `Kbd` | A small pill, highlighted text, and a key such as "Ctrl + K". |
| `Code`, `Blockquote` | Code in a line or a block, with colors for a `.language`, and a quote. |
| `Icon` | An icon by its Lucide name. The `.icon` of other components takes such a name too, or a character such as an emoji. |
| `PushButton` | A button with a label, icons and a loading state. |
| `ActionIcon`, `CloseButton` | Square buttons with an icon. The label is the tooltip. |
| `CopyButton` | Copies its value to the clipboard, and shows a check for a moment. |

## Inputs

| Component | Purpose |
| --- | --- |
| `Field` | A label, a note and an error around a control of your own. |
| `TextInput`, `TextArea` | One line of text, and several. |
| `PasswordInput`, `PinInput` | Hidden text with a button to show it, and a box for each character of a code. |
| `NumberInput` | A number to type or step. A double is in `data`. |
| `TagsInput` | Several short texts. An event has the tag in `text`, and 1 or 0 in `value`. |
| `Select`, `Combobox`, `Autocomplete` | A list, a list with a search field, and free text with suggestions. |
| `ColorInput` | A color as text, with a picker. |
| `DatePicker`, `TimePicker`, `Calendar` | A date, a time, and a month of days. |
| `FileInput`, `Dropzone` | Files from the system's picker or a drop. Both send `VV_FILES`. |
| `Transfer` | Two lists with buttons that move options across. |
| `ToggleSwitch`, `Checkbox`, `Radio`, `Chip` | One value that is on or off. |
| `CheckboxGroup`, `RadioGroup`, `ChipGroup`, `SegmentedControl` | Several options with one label. |
| `ValueSlider`, `RangeSlider`, `Rating` | A number, a range and stars. |

## Layout and surfaces

| Component | Purpose |
| --- | --- |
| `Stack`, `Group`, `SimpleGrid` | A column, a row that wraps, and equal columns that depend on the width of the window. |
| `Center`, `Container`, `Space` | Content in the middle, a column with a greatest width, and empty room. |
| `AppShell` | The frame of an app. `ShellHeader`, `ShellNavbar`, `ShellAside` and `ShellFooter` take their places around its content. |
| `TitleBar`, `WindowControls`, `ResizeHandles` | Parts for a window without the system's frame. |
| `Paper`, `Card`, `CardSection` | Boxes for content, and a part of a card that reaches its sides. |
| `Panel`, `PanelIcon`, `PanelActions`, `PanelFooter` | A section with a header that can collapse, and its parts. |
| `Divider`, `Indicator`, `ThemeIcon` | A line, a dot on a corner, and an icon on a colored square. |
| `ScrollArea`, `Scrollbar` | A box that scrolls, and a bar for a scroll node of your own. |
| `Spoiler`, `Carousel`, `Skeleton` | Content that is cut off, slides, and a placeholder that pulses. |
| `SplitPanel`, `SplitPane` | Two parts with a handle between them. |
| `PaneGroup` | Panes with tabs that the user drags and splits. A `VividPanes` holds and saves the layout. |
| `About` | The name, version and credits of an app. |

## Navigation, overlays and feedback

| Component | Purpose |
| --- | --- |
| `Breadcrumbs`, `Pagination`, `Stepper` | The way to a place, the pages of a list, and steps in order. |
| `NavLink`, `NavigationMenu` | A row of a sidebar, and links in a row with menus. |
| `StatusBar`, `StatusGroup`, `StatusItem` | A thin bar at the bottom, and its parts. |
| `Menu`, `ContextMenu`, `MenuBar` | Commands from a button, from a secondary click, and in a row for systems without a menu bar. |
| `Popover`, `HoverCard`, `Tooltip` | Panels that open from a button, under the pointer, and with a short text. |
| `Modal`, `ConfirmModal`, `Drawer` | A dialog, a question, and a dialog that slides in from an edge. |
| `OverlayHost` | Shows dialogs that `vivid_dialog` opens from anywhere. |
| `LoadingOverlay` | Covers its block while something loads. |
| `Spotlight`, `Tour` | A search over commands, and an explanation in steps. |
| `Alert`, `Notification` | A message in the page, and one on a raised card. |
| `ToastStack` | Shows the messages that `vivid_toast` sends. Put one in each window. |
| `Loader`, `Progress`, `RingProgress` | A wait, a bar and a ring. |
| `Transition`, `Presence`, `Collapse`, `Animated` | See [Motion](motion.md#show-and-hide). |

## Data and charts

| Component | Purpose |
| --- | --- |
| `List`, `Timeline`, `Avatar`, `AvatarGroup` | Text with bullets, events along a line, and people. |
| `Table`, `TableView` | A small table of text, and a table for large data that sorts, selects and resizes. |
| `VirtualList`, `TreeView`, `DataView` | Rows, a tree, and a list or grid with a filter. They build only what is on the screen. |
| `Tabs`, `TabBar`, `Accordion`, `AccordionItem` | Tabs with a panel, tabs of open documents, and sections that open. |
| `Draggable`, `DropTarget`, `SortableList` | Drag and drop, and rows that the user puts in order. |
| `BarChart`, `LineChart`, `AreaChart`, `ScatterChart`, `PieChart`, `Sparkline` | Charts, which are also readable with the arrow keys. A sparkline has no axes. |

## Editors, media and settings

| Component | Purpose |
| --- | --- |
| `CodeEditor` | Source code with highlighting, line numbers, search and diagnostics. |
| `MarkdownView`, `MarkdownEditor` | Formatted Markdown, and an editor that formats while you write. |
| `Picture`, `VideoView`, `GpuView`, `WebView` | See [Pictures, video and web pages](media.md). |
| `SettingsView`, `SettingsSection`, `SettingsRow`, `SettingsFooter` | Settings in pages, with a sidebar and a search field. |
| `ThemePicker` | A choice of themes. |
| `UpdatePrompt`, `UpdateNotice` | See [Updates](update.md). |
| `DevTools` | The inspector for a window. See [Performance](performance.md#measure-a-view). |

## Highlight code in a view of your own

The highlighter and the Markdown parser behind the editors also work alone. [language.h](../include/vivid/kit/language.h) turns source code into the spans of a node:

```c
size_t count = 0;
const VividSpan *spans = vivid_code_spans(ui, VV_LANGUAGE_JSON, json, strlen(json), &count);
Text(json, .font = "monospace", .wrap = true, .ink = vivid_theme(ui)->text,
     .spans = spans, .span_count = count);
```

For a long text that changes, keep a `VividCodeLines` in your state. `vivid_code_lines_set` looks again only at what is different, and `vivid_code_lines_spans` returns the colors of one line. [parse.h](../include/vivid/kit/parse.h) reads Markdown into blocks with `vivid_markdown_set`, or line by line with `vivid_markdown_row`.

## Conversations with a language model

Your app sends the requests, and these show the result. The text of a turn comes from outside, so its links only send `VV_URL`, and its pictures show their words.

| Component | Purpose |
| --- | --- |
| `ChatView` | A conversation that scrolls and follows new text. A `VividChat` can hold it. |
| `ChatMessage`, `StreamingText`, `Thinking` | One turn, text that is still being written, and the wait before it. |
| `Reasoning`, `ToolCall` | Folded details of a turn. |
| `Citation`, `Sources` | A numbered reference, and the list that it refers to. |
| `Composer` | The box to write in. Enter sends `VV_SUBMIT`. |
| `ModelPicker`, `ModelSettings` | A choice of models, and how one answers. |
| `Cost`, `TokenMeter` | What a conversation cost, and how full the context is. |

To see every component with its states, run the [gallery](develop.md#look-at-the-components).
