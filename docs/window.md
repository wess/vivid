# Windows, menus and the clipboard

An app describes its first window in `VividApp`, and can open more. This page covers what a window can look like, how to move it between displays, and how to use the menus and the clipboard of the system. [Platform setup](platforms.md#know-what-each-system-has) lists what each system lacks. Where something is missing, the function returns false, zero or `NULL`.

## Open a window

```c
static const VividApp notes = {
    .title = "Notes", .width = 900, .height = 640, .id = "io.example.notes",
    .view = view, .update = update,
};

int main(int argc, char **argv) {
    static Notes state;
    return vivid_run(&notes, &state, argc, argv);
}
```

`vivid_open(ui, &app, &state)` opens another window from an event. Each window has its own view and its own state, which must outlive it. Shortcuts, fonts and pictures are shared.

| Member of `VividApp` | Purpose |
| --- | --- |
| `.min_width`, `.max_width` and the same for height | Limits for the size. |
| `.kind` | `VV_WINDOW_POPUP` has no title bar and stays above the others. `VV_WINDOW_FLOATING` is for tool windows. |
| `.restore` | A rectangle that you store. The window opens there, and keeps it up to date. |
| `.display` | The `id` of the display to open on. |
| `.fixed_size`, `.no_move`, `.no_minimize` | Take these away from the user. |
| `.hidden`, `.unfocused`, `.maximized`, `.fullscreen` | How the window starts. |
| `.stay_open` | Closing the last window hides it, and the app keeps running. |

`vivid_window(ui, command)` closes, hides, raises, minimizes or zooms a window. `VV_CLOSE` arrives before a window closes. To ask about unsaved changes, call `vivid_keep_open(ui)` there and show a dialog.

`vivid_windows(ui, list, capacity)` lists the open windows, the front one first, and `vivid_window_active(ui)` returns the one that has the keyboard. `vivid_window_native(ui)` returns the `NSWindow`, `HWND`, X11 window or Wayland surface for a library that needs it. Its `.compositor` is "Wayland" or "X11" on Linux.

Linux desktops group windows and find their icon by the app's `.id`. `vivid_window_app_id` changes it for one window.

## Draw your own title bar

Set `.frame` to `VV_FRAME_HIDDEN` to put content behind the title bar, or to `VV_FRAME_NONE` for a window without any. The `TitleBar` component draws a bar that moves the window, with buttons where the system has none.

On Linux the window manager has a say in this too, so ask who draws what:

```c
const VividDecorations d = vivid_window_decorations(ui);
if (d.own) TitleBar(.title = "Notes");
```

`d.tiled` names the edges that touch another window or the end of the screen. These need no shadow and no round corners. If you draw a shadow in a transparent window, tell the system its width with `vivid_window_inset`, so that it aligns windows by what the user sees.

## Let the desktop shine through

`.backdrop` is opaque, transparent or blurred, and `.clear` is the color above it. Change both while the window is open with `vivid_window_backdrop`:

```c
vivid_window_backdrop(ui, VV_BACKDROP_BLURRED, VV_RGBA(0x101418, 0.7f));
```

On Windows and X11, a window that opened opaque stays opaque. Open it transparent if you want to switch later. Blur on Linux needs a compositor that offers it, such as KWin.

## Use tabs on macOS

Windows with the same `.tab_group` can share a window with tabs. `vivid_window_tabs` lists them, and `vivid_window` moves between them with `VV_WINDOW_NEXT_TAB`, `VV_WINDOW_PREVIOUS_TAB` and `VV_WINDOW_SELECT_TAB`. Set another group with `vivid_window_tab_group`.

## Find the displays

`vivid_displays` fills an array with the bounds, the scale, the name and the `id` of each display. `vivid_window_display` tells which one a window is on. The `id` stays the same when a display is plugged in again, so you can store it with the position of a window.

## Add menus

```c
static const VividMenuItem file[] = {
    {.label = "New Note", .action = NEW},
    {.label = "Open…", .action = OPEN},
    {0},
    {.label = "Close", .system = VV_MENU_CLOSE},
};
static const VividMenuItem menus[] = {{.label = "File", .items = file, .count = 4}};

vivid_bind(ui, "cmd-n", NEW, NULL);
if (!vivid_menus(ui, menus, 1)) state->menubar = true; /* Draw a MenuBar in the view. */
```

An item sends `VV_INVOKE` with its action, and shows the shortcut that is bound to it. An item without a label is a line between groups. Only macOS has a menu bar for the whole system, so show the `MenuBar` component with the same items elsewhere.

To disable items that make no sense at the moment, give Vivid a function. It runs for each item when a menu opens:

```c
static bool possible(Vivid *ui, const void *state, unsigned action) {
    const Notes *s = state;
    return action != DELETE || s->selected >= 0;
}

vivid_menu_check(ui, possible);
```

| Function | Where the menu shows |
| --- | --- |
| `vivid_menus` | The menu bar of macOS. |
| `vivid_dock_menu` | The icon in the Dock, or the button in the taskbar of Windows. |
| `vivid_tray` | The menu bar of macOS, or the notification area of Windows. |
| `vivid_recent` | Adds a file to the list of recent documents. |

Windows starts your program again with `--action` when the user picks an item from the taskbar. `vivid_run` passes the item on to the program that is already open, and ends the new one.

## Use the clipboard

| Function | Purpose |
| --- | --- |
| `vivid_clipboard_set`, `vivid_clipboard` | Write and read text. |
| `vivid_clipboard_set_with`, `vivid_clipboard_metadata` | Text along with a note for your own app, such as the format it had. |
| `vivid_clipboard_set_image`, `vivid_clipboard_image` | Pixels. |
| `vivid_clipboard_set_picture`, `vivid_clipboard_picture` | A picture as a file, such as SVG or a moving GIF. |
| `vivid_clipboard_files` | The paths of files that were copied in a file manager, one on each line. |
| `vivid_clipboard_set_secret` | For passwords. See [Handle secrets](security.md#handle-secrets). |
| `vivid_selection_set`, `vivid_selection` | The text that a middle click pastes on Linux. |

What you read lasts until the next frame is built. The metadata comes back only with the text that it was copied with:

```c
vivid_clipboard_set_with(ui, "Buy milk", "{\"kind\":\"task\",\"done\":false}");

const char *text = vivid_clipboard(ui);
const char *note = vivid_clipboard_metadata(ui, text); /* NULL if another program copied since. */
```

Everything on the clipboard can come from another program, and so can the metadata on macOS and Windows. Check it like a file from a stranger.

A headless run has a clipboard of its own, which `--clipboard` fills.

## Open links and files

`vivid_open_url` opens `http`, `https` and `mailto` links and refuses all others. `vivid_open_path` opens a file with its usual app, and `vivid_reveal_path` shows it in the file manager. `vivid_pick` asks the user for files, and `vivid_prompt` asks a question. Both answer with an event.

On macOS, `vivid_url_scheme(ui, "notes", ACTION)` makes your app the one that opens `notes://` links. The bundle must name the scheme in its `Info.plist`. The links arrive as `VV_URL`. Any web page can contain such a link, so never delete or send something because of it without asking.
