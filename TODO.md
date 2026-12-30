# TODO

What Vivid needs before the Synapse desktop app can be rewritten in C with no Rust left in it. Vivid has to replace GPUI, the parts of guise Synapse uses, `tray-icon`, and the direct AppKit calls.

This list comes from Vivid's working tree and Synapse 1.22.0, read on 2026-12-28. Line numbers will drift.

**Labels**

- **[blocker]** Synapse can't ship without it.
- **[parity]** Synapse does this today, but a page can be ported before it exists.
- **[later]** Worth having. Synapse doesn't depend on it.

**The size of the job.** Synapse uses few components: text, title, icon, button, badge, text input, password input, folder input, status bar, menu bar, bar chart, code editor, and Markdown editor. It has no modals, selects, tables, or tooltips. Text layout and editing are most of the work.

## 1. Fix these bugs first

The first five were reproduced with a headless probe. The last two come from reading the code and still need confirming.

- [x] **[blocker]** Clicks pass through panels. An opaque node drawn over a button doesn't stop the button being pressed. Add a way for a node to block hits. Menus depend on it.
- [x] **[blocker]** `VV_SCROLL` with `VV_GRID` computes the wrong limit. Two 100 pt rows of four in a 100 pt view give a limit of 700 instead of 100, because `arrange` adds up every child's height (`src/layout.c:118`). Check `VV_OVERLAY`, which shares that code. The grid path also doesn't clamp `.scroll` to the limit.
- [x] **[blocker]** Running out of string space drops nodes. All strings in a frame share 64 KB (`VV_STRINGS`), and one 70 KB label disappears with only the overflow flag set. A long document exceeds this. Grow the storage instead.
- [x] **[parity]** Rows and columns never shrink their children. Two 80 pt children in a 100 pt row overflow it. See Layout.
- [x] **[parity]** A nested scroll area at its limit still consumes the wheel event, so the outer area doesn't move.
- [x] **[parity]** The window may not redraw during a live resize on macOS and Windows, because the system runs its own event loop during the drag and `vivid_frame` is only called from ours.
- [x] **[later]** On Wayland, `mouse_leave` doesn't clear hover. X11 and Windows do.

## 2. Event loop and background work

Synapse reads its database, polls every 5 seconds, and runs installs off the UI thread. The loop currently sleeps until input arrives, and the public API can't wake it.

- [x] **[blocker]** `vivid_wake(ui)`: safe to call from any thread, wakes the loop, and requests a frame. Use a posted `NSEvent` on macOS, `PostMessage` on Windows, and an `eventfd` or pipe in the `poll` set on X11 and Wayland.
- [x] **[blocker]** A way to hand results to the UI thread, so workers never touch app state. For example, `vivid_post(ui, action, data)` delivered to `update` as a `VV_MESSAGE` event. Define who frees `data`, including when the window closes first.
- [x] **[blocker]** Timers, one-shot and repeating, delivered as events.
- [x] **[parity]** A first-frame event, so slow startup work runs after the window is visible.
- [x] **[blocker]** Tests: post from several threads under ThreadSanitizer, and confirm that an idle window uses no CPU.

## 3. Input

- [x] **[blocker]** Letters, digits, punctuation, Page Up, Page Down, and function keys. `VividKeyboardKey` has 12 keys, so an app can't express Cmd+S.
- [x] **[blocker]** Stop dropping Command key presses on macOS (`src/platform/mac.c:186`).
- [x] **[blocker]** Window-level shortcuts. Keys go only to the focused node, so Escape does nothing when nothing has focus. Send unhandled keys to `update`. Synapse needs Cmd or Ctrl with S, W, Q, H, M, Z, Shift+Z, X, C, V, and A.
- [x] **[blocker]** Pointer position, button, modifiers, and click count on press events. `VV_PRESS` currently reports `x` and `y` as 0.
- [x] **[blocker]** Drag events for any node: down, move, and up, captured until release. Text selection and turning the memory map both need them.
- [x] **[parity]** Right-click, for the editor context menu.
- [x] **[parity]** Precise trackpad scrolling, including horizontal. Only `scrollingDeltaY` is read today.
- [x] **[parity]** Cursor shapes: arrow, pointing hand, I-beam, open hand, and closed hand. Wayland always shows `left_ptr`.
- [x] **[parity]** A focus ring color the app can set, shown for keyboard focus only. It is fixed at `0x82d6bb` and also appears after a click (`src/paint.c:27`).

## 4. Layout

- [x] **[blocker]** Height that depends on width. `measure` runs before widths are known, so wrapped text can't report its height. Everything in Text depends on this change, so do it before adding more layout features.
- [x] **[blocker]** `min_width`, `max_width`, `min_height`, and `max_height`. Synapse uses them more than 100 times.
- [x] **[blocker]** Shrinking, so a long label gives up space before the button beside it.
- [x] **[blocker]** Separate padding per side. There is one value for all four, and Synapse sets horizontal and vertical padding separately more than 80 times.
- [x] **[parity]** Space-between alignment (53 uses). A flexible spacer works in the meantime.
- [x] **[parity]** Wrapping rows (6 uses) and baseline alignment (4 uses).
- [x] **[blocker]** An overlay layer drawn last and not clipped by its parents, placed relative to another node and kept inside the window. Menus need it.
- [x] **[blocker]** `vivid_rect(ui, key)`: read a node's position from the last frame. Overlays, drag handling, and the map need it.
- [x] **[parity]** `vivid_scroll_to(ui, key)`, so keyboard focus and the caret stay visible.
- [x] **[later]** Virtual lists. Synapse loads at most 100 memories, so this can wait. The node limit already goes to 65,536.

## 5. Text

- [x] **[blocker]** Word wrap. Text breaks only at `\n`. A 394 pt label in an 80 pt box stays on one line.
- [x] **[blocker]** Truncation with an ellipsis, and a maximum line count.
- [x] **[blocker]** Styled runs in one text node: color, weight, italic, underline, strikethrough, font, and background. Markdown and syntax highlighting need them.
- [x] **[blocker]** A monospace font, and named font families. There is one system font per platform.
- [x] **[blocker]** Text measurement in the public API: size, offset at a point, and position of an offset. The editors and map labels need all three.
- [x] **[blocker]** Font fallback on Linux and Windows. Linux loads one `sans-serif` face, Windows uses Segoe UI and rejects anything above U+FFFF, and both draw a replacement character for the rest. macOS already falls back.
- [x] **[parity]** Text shaping: Core Text on macOS, DirectWrite on Windows, HarfBuzz on Linux. Glyphs are placed one code point at a time, so there is no kerning, combining marks are wrong, and Arabic and Indic scripts don't work.
- [x] **[parity]** Color emoji. Glyphs are stored as gray masks. Users' memories contain emoji.
- [x] **[blocker]** An atlas that grows or evicts. It is fixed at 1024 × 1024 with 4,096 glyphs, and a full atlas drops text. Test with a long mixed-language document at 2x scale.
- [x] **[later]** Right-to-left text.

## 6. Text editing

Today the app owns the string and the caret, and Vivid draws the caret. That is too much for every app to rebuild. Put a reusable editing model in Vivid that has no drawing code and can be tested without a window.

- [x] **[blocker]** Editing model: a growable buffer, selection, and undo and redo that group typing.
- [x] **[blocker]** Movement and deletion by grapheme, word, line, and document. Follow each platform's conventions, such as Option+Left on macOS and Ctrl+Left elsewhere.
- [x] **[blocker]** Mouse selection: click, drag, double-click for a word, triple-click for a line, Shift+click, and scrolling while dragging past an edge.
- [x] **[blocker]** Clipboard read and write on all four hosts, with cut, copy, paste, and select all.
- [x] **[blocker]** Input methods and dead keys. macOS reads `characters` from raw key events, so accents and Japanese or Chinese input don't work. Use `NSTextInputClient` on macOS, IMM32 or TSF on Windows, and `text-input-v3` on Wayland. X11 has basic XIM input without inline preview.
- [x] **[blocker]** Single-line input with a label, placeholder, disabled state, and submit on Enter.
- [x] **[blocker]** Password input: hide the text, block copy and cut, keep the value out of `--tree` output, and wipe the buffer when done. Synapse types vault secrets into this field.
- [x] **[blocker]** Multi-line input with wrapping and scrolling.
- [x] **[parity]** A blinking caret that stops when the window loses focus.

## 7. Editors

Build both on the editing model. Guise's versions are the reference: about 3,600 lines for Markdown and 4,150 for code.

- [x] **[blocker]** Markdown editor with live preview. Synapse uses it for memories, `SOUL.md`, and skills.
  - [x] Headings, bold, italic, inline code, links, lists, task lists, quotes, and fenced code.
  - [x] Show the raw syntax on the line being edited and formatted text everywhere else.
  - [x] Click a checkbox to toggle it, and Cmd+click a link to open it.
  - [x] Continue lists on Enter. Cmd+B, Cmd+I, and Cmd+K shortcuts.
- [x] **[parity]** Read-only Markdown from the same parser.
- [x] **[blocker]** Code editor with line numbers, a monospace font, and highlighting for JSON, TOML, and Markdown. YAML is plain text in Synapse today.
- [x] **[blocker]** Fuzz the Markdown parser and the highlighters. They read files written by other programs.

## 8. Drawing

- [x] **[blocker]** Icons that take a color. Synapse uses 59. Convert the SVGs to masks at build time, and let `VV_IMAGE` be tinted. Images are always drawn with white today.
- [x] **[blocker]** Borders on one side. Synapse uses single-side borders about 30 times, mostly as dividers.
- [x] **[parity]** A custom drawing node with lines, circles, rings, and text at a point. The memory map needs it. Lines can't be drawn at an angle today, and need a new shape in the Metal, HLSL, and GLSL shaders and in the PNG renderer.
- [x] **[parity]** Opacity for a node and its children.
- [x] **[parity]** HiDPI on X11. The scale is always 1 (`src/platform/x11.c:147`).
- [x] **[later]** Fractional scaling on Wayland.

## 9. Window and desktop

- [x] **[blocker]** Minimum size set by the app. All four hosts use 480 × 360. Synapse needs 900 × 620.
- [x] **[blocker]** A close event the app can refuse, for unsaved documents.
- [x] **[blocker]** Hide, show, raise, minimize, zoom, and quit. On macOS, closing the window hides Synapse and leaves it in the menu bar, so the loop must keep running with no visible window. It currently exits.
- [x] **[blocker]** Light or dark mode: read the current setting and get an event when it changes.
- [x] **[blocker]** The macOS menu bar, with submenus, separators, shortcuts, and the standard Edit, Services, and Window items.
- [x] **[blocker]** A menu bar for Windows and Linux, drawn by Vivid with the overlay layer.
- [x] **[blocker]** A macOS menu bar status item with a template icon and a menu whose text can change while the app runs. Show and hide the Dock icon with the window.
- [x] **[blocker]** A native folder picker. Use the desktop portal on Linux.
- [x] **[blocker]** Open a URL in the browser.
- [x] **[parity]** App ID and window icon. Wayland always reports `vivid` as the app ID.
- [x] **[later]** Remember window size and position.
- [x] **[later]** Multiple windows. Synapse uses a second window only for its update prompt, which can be a panel in the main window.

## 10. Components

Keep these in optional headers above the core, like `vivid/layout.h`, and support them in `.vv` files.

- [x] **[blocker]** Theme: named colors for light and dark, plus text sizes and spacing.
- [x] **[blocker]** Button in filled, light, and subtle styles, with an icon, disabled state, and danger color.
- [x] **[blocker]** Text and title sizes, dimmed text, badge, icon, and status bar.
- [x] **[blocker]** Scroll area with a visible, draggable scrollbar that keeps its own position.
- [x] **[blocker]** Menu and context menu, with arrow keys, Escape, and click outside to close.
- [x] **[parity]** Tabs, and a folder input that uses the native picker.
- [x] **[parity]** Bar chart with an axis, labels, and values on hover.

## 11. Accessibility

- [x] **[parity]** Keyboard access to every control, with a visible focus ring.
- [x] **[parity]** Contrast checks for both themes.
- [ ] **[later]** Screen reader support: `NSAccessibility` on macOS, UI Automation on Windows, and AT-SPI on Linux. The roles and labels in the `--tree` output are a good starting point. Design the text and component APIs with this in mind, because adding it afterward is much harder.
- [x] **[later]** Follow the system's reduced motion setting.

## 12. Quality and release

- [x] **[blocker]** CI that runs `goose check` on macOS, Windows, and Linux. The only workflow today publishes the website.
- [x] **[blocker]** CI builds with AddressSanitizer and UndefinedBehaviorSanitizer. Synapse is giving up Rust's memory checks, so this has to replace them.
- [x] **[blocker]** Headless flags for drags, selection, modifiers, clipboard contents, and light or dark mode.
- [x] **[parity]** PNG comparison tests for each component in light and dark, at 1x and 2x.
- [x] **[blocker]** A clear rule for what happens when a limit is reached. Dropping nodes silently isn't acceptable in an app.
- [ ] **[blocker]** Tagged releases, a changelog, and a license file. The checkout has no license.
- [x] **[parity]** Launch time, memory, and binary size compared with the current app. It takes about 200 ms to show its first frame, and its binary is 22.7 MB. The gallery binary is 3.1 MB, and a small Vivid app shows its first frame after about 135 ms.

## Order of work

Each step ends with a Synapse page running on Vivid, so gaps show up early.

1. **Bugs, layout, wrapping, icons, and theme.** Port Stats, which is read-only apart from a few buttons.
2. **Wake, messages, and timers.** Port Logs and Mesh with live data.
3. **Input, the editing model, clipboard, and input methods.** Port Vaults, Servers, and Settings.
4. **Both editors.** Port Memories, Skills, and documents.
5. **Menus, status item, window lifecycle, and folder picker.** The app can now replace the current one on macOS.
6. **Custom drawing.** Port the memory map.
7. **Windows and Linux to the same level.**

## Not Vivid's job

The full C rewrite also needs these. They belong in Synapse or their own libraries.

- SQLite storage and search, JSON, TOML, YAML, and the MCP server.
- HTTP with TLS, sync, encryption, and macOS Keychain access.
- Starting and supervising worker processes.
- The updater: checking releases, verifying signatures, and installing. Guise does this today in about 3,500 lines. Vivid only draws the prompt.
- App bundles, signing, notarization, and installers. `goose install` only installs a binary.

## Decide before starting

- [x] **Who owns editing state?** Suggested: the app holds an opaque `VividEditor` and passes it to the view. The app still owns its state, without reimplementing editing.
- [x] **Do the components live in Vivid or in a separate C version of guise?** Suggested: keep them in Vivid until a second app needs something different.
- [ ] **Which platforms does the first release cover?** Suggested: macOS first, but design the text, clipboard, and input method APIs against all four hosts.
