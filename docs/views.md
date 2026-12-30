# Views and layout

A view describes a tree for the current state. There are three ways to write one. They create the same nodes, and you can mix them in one app.

| Form | Choose it for | Needs |
| --- | --- | --- |
| [C blocks](#lay-out-with-blocks) | Nested layout in plain C, with editor completion | `<vivid/layout.h>` |
| [`.vv` files](#write-a-view-in-a-vv-file), optional | Shorter syntax, and property names checked before compilation | Goose 0.3.0 or later and a plugin entry |
| [Direct node calls](#add-nodes-directly) | A node's ID, or a parent you choose by name | `<vivid.h>` |

The sizing, flow, and clipping sections below apply to all three. They show C member names such as `.width`. In a `.vv` file, drop the dot and use a colon.

Nodes are the engine's own elements, without a theme. For buttons, inputs and text that look finished, use the [components](components.md) of the kit, which you write in the same blocks.

## Lay out with blocks

Include `<vivid/layout.h>`. Each element takes `VividNode` initializers, and a block after it holds its children. Conditions and loops work inside a block.

```c
#include <vivid/layout.h>

static void settings(Vivid *ui, const void *data) {
    const Settings *state = data;
    Column(.width = VV_FILL, .gap = 12, .padding = 8) {
        Text("Settings", .font_size = 23, .bold = true);
        Row(.gap = 8) {
            for (unsigned i = 0; i < state->count; ++i)
                Text(state->names[i], .font_size = 14);
        }
        if (state->dirty) Text("Unsaved changes", .font_size = 11);
    }
}
```

| Element | Creates |
| --- | --- |
| `Column`, `Row`, `Grid`, `Overlay` | A group with that flow. |
| `Scroll`, `Toggle`, `Slider`, `Image` | A node with that role. |
| `Text`, `Button`, `Textbox` | A node with that role. The first argument is its text. Pass `NULL` for none. |
| `VV_INSIDE(call)` | A block for any call that returns a node, such as a function of your own. |

Elements read two variables from the enclosing scope, so keep these names: `ui`, and `parent` for the current node. Inside a block, `parent` is that block. A helper that takes `VividId parent` adds to whichever block calls it.

```c
static void field(Vivid *ui, VividId parent, const char *name) {
    Row(.gap = 8) { Text(name); }
}

Column(.gap = 12) { field(ui, parent, "Display"); }
```

If a helper gives that argument another name, its elements attach to the root. In a block, `break` and `continue` leave the block, so they can't control a loop around it. A `.vv` file has no such limit.

A helper that returns its node can take children. The block doesn't run if the helper returns `VV_NONE`.

```c
static VividId panel(Vivid *ui, VividId parent, const char *name) {
    const VividTheme *t = vivid_theme(ui);
    const VividId box = VV_NODE(ui, parent, .padding = 12, .gap = 8, .fill = t->surface, .radius = 8);
    vivid_title(ui, box, (VividTitle){.text = name, .order = 5});
    return box;
}

VV_INSIDE(panel(ui, parent, "Display")) { Label("Brightness"); }
```

`Text`, `Button` and `Textbox` are white unless you set `.ink`, whatever the theme is. On a light page you can't read them. With the kit, use `Label` and `Title`, which take the color of the theme, or set `.ink = vivid_theme(ui)->text`. Ink with every channel at zero also selects white, so fade black text to a small alpha or leave the element out.

## Write a view in a .vv file

A `.vv` file is C with a shorter form for elements. It is optional, and an app without one needs no plugin. To use it, you need Goose 0.3.0 or later and the plugin entry from [Install with Goose](install.md#enable-vv-views). Put the file under `src/`, and declare its functions in a header as you would for a `.c` file.

```c
#include <vivid/layout.h>

void settings(Vivid *ui, const void *data) {
    const Settings *state = data;
    column(width: fill, gap: 12, padding: 8) {
        text("Settings", size: 23, bold);
        row(gap: 8) {
            for (unsigned i = 0; i < state->count; ++i)
                text(state->names[i], size: 14);
        }
        if (state->dirty) text("Unsaved changes", size: 11);
    }
}
```

The elements are the ones above in lowercase. Every `VividNode` member is a property, and any C expression is a value. The components of the kit are elements too, such as `pushbutton("Save", action: SAVE)`. For those, include `<vivid/kit.h>`.

| Form | Meaning |
| --- | --- |
| `gap: 8` | Set a member. `size` is short for `font_size`. |
| `bold` | Set a Boolean member to true. Use `bold: selected` for a condition. |
| `width: fill`, `auto`, `flex(2)` | `VV_FILL`, `VV_AUTO`, and `VV_FLEX(2)` for `width` and `height`. |
| `align: center` | `start`, `center`, `end`, `stretch`, `baseline`, `between`, `around`, or `evenly` for `align` and `justify`. |
| `flow: row` | `column`, `row`, `grid`, or `overlay` for `flow`. |
| `variant: light`, `color: danger`, `gap: sm` | On a component, the names of its variants, tones and sizes. |

The text of `button` and `textbox` is optional. End an element with a semicolon or give it a block in braces. The translator reports a misspelled or repeated property, and an `action` without a `key`, at its line in the `.vv` file. Compiler errors and the debugger also use those lines.

- Element names are reserved at the start of a statement, and so are the names of the components, such as `label` and `card`. Rename a C function called `text` or `slider` before you call it from a `.vv` file.
- Elements inside a `#define` aren't translated. Use a function, or the C blocks.
- Keep preprocessor directives outside an element's parentheses.
- C language servers don't understand the element syntax. Associate `.vv` with C for highlighting, and use C blocks where you want completion.

To see the generated C, run `sh tools/view FILE` from the Vivid checkout, or read `build/gen/` after a build.

## Add nodes directly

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
| `.grow = 1` | Start from the size of the content, and share the free space on top of it. |
| `.min_width`, `.max_width` and the same for height | Limits for every kind of size. |
| `.aspect = 16 / 9.0f` | Width divided by height, when only one of them is known. |

For parts of the parent beyond the size, such as a padding of 5 percent or a width of at most half, set `.share`. It follows the rules for percentages in CSS:

```c
Column(.width = VV_FILL, .share = &(VividShare){.padding = 0.05f, .max_width = 0.5f}) {}
```

Set `.margin` for room outside a node, and `.pad` for padding on single sides. Both take `VV_EDGES(top, right, bottom, left)` or `VV_XY(x, y)`. A margin of `VV_PUSH` takes all free space, which moves a node to the far side.

When a row or a column has too little room, its children shrink. A child with a fixed width gives up space too, so a label next to an icon can squeeze the icon. Set `.rigid = true` on what must keep its size, and `.min_width` on what may shrink only so far. Text with `.wrap` shrinks to its longest word, and text with `.ellipsis` to nothing. Other text keeps its width and overflows. A node that clips or scrolls can lose its whole size. Children of a `VV_SCROLL` node keep their size in the direction that scrolls.

```c
Row(.width = VV_FILL, .gap = 8, .align = VV_CENTER) {
    Column(.width = 24, .height = 24, .rigid = true, .radius = 12, .fill = VV_COLOR(0x9ae1c2));
    Text(state->names[0], .wrap = true, .max_lines = 1, .ellipsis = true);
    Text("12 KB", .margin = {.left = VV_PUSH}, .rigid = true);
}
```

The pixel scale affects rendering. Views and pointer events use logical points. Query the current frame size with `vivid_width(ui)` and `vivid_height(ui)` when you need a breakpoint.

## Choose a flow

| Flow | Placement |
| --- | --- |
| `VV_COLUMN` | Stack children vertically. Also the default. |
| `VV_ROW` | Place children left to right. |
| `VV_GRID` | Arrange children into equal-width columns using `.columns`, with row heights set by their tallest measured child. |
| `VV_OVERLAY` | Stack children across the same inner rectangle in insertion order. |

Use `.align` for the cross axis and `.justify` for extra space on the main axis. Alignment values are `VV_START`, `VV_CENTER`, `VV_ALIGN_END`, `VV_STRETCH`, and `VV_BASELINE` for text of different sizes in a row. `.justify` also takes `VV_BETWEEN`, `VV_AROUND` and `VV_EVENLY`. A child replaces the alignment for itself with `.self`. Use padding inside a container and gaps between its flowing children.

With `.wrap = true`, the children of a row go to a new line when they don't fit. `.wrap_reverse` starts with the last line, and `.lines` spreads the lines over the free space. A grid takes `.tracks`, one length for each column, and its children can take several cells with `.column_span` and `.row_span`.

Absolute children use `.absolute = true` and position themselves relative to the parent's padded origin. `.x_fraction` is a proportion of the available horizontal travel after subtracting the child's width. This is useful for positioning a slider thumb.

A node with a `.layer` above zero draws on top of the page, outside the clips of its parents. `.anchor` places it next to its parent, or next to the node whose key is in `.anchor_to`, and it changes sides when it doesn't fit. The menus and dialogs of the kit are layers. Use those before you build your own.

## Clip and scroll

Set `.clip = true` to clip descendant drawing and pointer hits to the node's rectangular bounds. `.clip_x` and `.clip_y` do this for one axis. `VV_SCROLL` also clips, and its content can be larger than the node. With `.keep_scroll = true` and a key, Vivid holds the offset. The `ScrollArea` of the kit does this and adds a scrollbar.

```c
Scroll(.key = "log", .keep_scroll = true, .width = VV_FILL, .height = VV_FILL) {
    for (size_t i = 0; i < state->count; ++i) Text(state->names[i]);
}
```

To hold the offset yourself, leave out `keep_scroll`, give the node an action, and set `.scroll` from your state. A wheel event sends the new offset in `event.value`. Apply it on the next view build.

```c
VividId viewport = VV_NODE(ui, parent, .role = VV_SCROLL,
    .key = "gallery", .action = SCROLL_GALLERY, .scroll = state->offset,
    .width = VV_FILL, .height = VV_FILL, .gap = 12);
```

A scroll node scrolls down, or sideways with `.flow = VV_ROW`. `.scroll_both` scrolls in both directions. A nested scroll node that reached its end passes the wheel on to the one around it.

A view may run more than once for a frame, so it must be safe to repeat for the same state. Don't change your state in it. For lists with thousands of rows, use a [component that builds only what shows](performance.md#keep-a-view-cheap).
