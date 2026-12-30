# Writing a component

The kit sits on top of the engine's public API. Components are functions: they read a struct of options, add nodes under a parent, and return a node. There are no component objects to create or free.

## Shape

```c
typedef struct {
    VV_BOX;              /* Key, size, margin, tooltip. Every component has it. */
    VV_SEND;             /* Action, handler, disabled. Only for components that send events. */
    const char *label;
    VividScale size;     /* VV_SM by default. */
} VividFooBar;
VividId vivid_foobar(Vivid *ui, VividId parent, VividFooBar p);
#define FooBar(...) VV_MAKE_TEXT(vivid_foobar, VividFooBar, label, __VA_ARGS__)
```

- The macro `FooBar`, the function `vivid_foobar`, the struct `VividFooBar` and the `.vv` element `foobar` share one name.
- Use `VV_MAKE_TEXT` when the first argument is text, and `VV_MAKE` otherwise.
- Zero means the default for every member. State the default in a comment on the member.
- Return the node that should hold a block of children. Return `VV_NONE` when a block must not run, such as in a closed dialog.
- Public declarations go in `include/vivid/kit/AREA.h`. Code goes in `src/kit/AREA/`, with one component or helper per file. File names are lowercase letters only.

## State and events

- The application holds values such as text, selections and whether a dialog is open. The component shows them and sends `VV_CHANGE`, `VV_PRESS`, `VV_SUBMIT` or `VV_DISMISS`.
- Keep short-lived state, such as an open list or a highlight, in `vivid_state`. Name it with `vivid_subkey(key, "...")`. A name must be unique for the component and always ask for the same size. `editor`, `autofocus` and `scrollbar` belong to the engine.
- Build the key with `VV_KEYED`. Give each interactive part a key derived from it.
- A component with one interactive node uses `VV_CONTROL`. One with several uses a `VvWire`, and its parts call `vv_send`.
- A component that sends a position puts it in `index`, and the option's label in `text`.
- Handlers run after the view returns. Copy what they need with `vivid_copy`, `vv_options` or `vv_items`. Never keep a pointer to an application's array.
- Large data comes from a callback that takes a context and an index, so only the visible rows are built.

## Look

- Take every color, size and font from `vivid_theme`. Resolve component colors with `vv_solid`, `vv_soft` or `vv_surface`.
- Check light and dark, disabled, hover, focus and error.
- Popups start from `vv_panel`. Rows of lists and menus use `vv_item`.

## Keyboard and assistive technology

- Everything works from the keyboard. Set a role and a label on each control.
- One component is one Tab stop. Arrow keys move inside it.
- A popup takes the keyboard with `trap`, and focus returns when it closes. Its rows use `VV_KEEP_FOCUS`.
- Presses outside and Escape close popups.

## Cost

- A still window uses no processor time. Call `vivid_animate` and `vivid_cycle` only while something moves, and stop when `vivid_reduced_motion` is true.
- Don't allocate per frame. Frame storage comes from `vivid_copy` and `vivid_format`. Memory that lasts belongs to a `vivid_state` with a drop function.
- Text, files and pasted data are untrusted. Check sizes before arithmetic, and limit recursion.

## Tests

Each area has `tests/kit/AREA.c`, which drives components with real pointer and key events, and a page in `examples/gallery/src/pages/AREA.c`.
