# Changelog

This file lists what changes for people who use Vivid. The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

## [Unreleased]

## [0.1.0] - 2026-12-30

The first release.

### Added

- A kit of about 150 components in `<vivid/kit.h>`, with themes in light and dark. See [Components](docs/components.md).
- `.vv` files, which hold views in a shorter form. They need Goose 0.3.0.
- Text with wrapping, ellipses, styled spans, shaping, right-to-left scripts, font fallback and color emoji. Font lists, OpenType features and the measures of a font.
- Text editors with selection, undo, the clipboard and input methods, and editors for code and Markdown.
- Forms with rules, springs and animations with curves of your own, and settings pages.
- Highlighting and Markdown parsers for views of your own.
- Layout: shrinking, limits, margins, wrapping in both directions, grid tracks, percentages as in CSS, clipping of one axis, layers and scroll nodes that keep their own offset.
- Nodes that work out the size of what they paint, with `.measure`.
- Several shadows on a node, gradients with stops and in Oklab, and dashed borders that follow round corners.
- Custom drawing with lines, arcs and vector paths that take gradients, dashes and line ends, and pictures in PNG, JPEG and other formats.
- SVG drawings with text, gradients, patterns, markers, masks, filters and blend modes.
- Threads, messages, timers and assets that load in the background.
- More than one window, and functions for menus, the tray, file dialogs, prompts, links and the system keychain.
- Menus for the Dock icon and the taskbar button, and a check that disables items when a menu opens.
- Windows that change between opaque, transparent and blurred, tabs on macOS, title bars of your own on Linux, and the native handles of a window.
- A clipboard with files, whole picture files, and metadata for your own app.
- Themes for a part of the window with `Themed`.
- Shortcuts with scopes, sequences, arguments and letters of any alphabet, and queries for a list of shortcuts.
- Drag and drop, dropped files, every key of the keyboard, and events on their way down to a node.
- Input methods for nodes that keep their own text, and groups in the Tab order.
- Web views on macOS and Windows, video feeds, and screen recording on macOS, Windows and X11.
- An updater that replaces a macOS app or an AppImage in place, and opens the page of the release elsewhere. An app with its own installer can use its windows too.
- Pane layouts that join, and the place of every pane in one.
- Developer tools for a running window, and a gallery of all components.
- Headless options for drags, menus, hovering, the clipboard, the appearance and waiting.
- The MIT license.
- Checks with sanitizers, random input and damaged files, and a workflow that runs them on macOS, Linux and Windows.

### Changed

- When update returns false for `VV_INVOKE`, the next shortcut with the same keys runs, and then the key itself goes on. Return true for an action that you handled.
- `vivid.h` is split into headers in `include/vivid`. It still includes all of them.
- `VividApp.nodes` and `.instances` are upper limits. Zero selects 65,536 and 262,144, and memory grows as needed.
- `vivid_node` returns `VV_NONE` when it can't add a node.
- Windows draws text with DirectWrite in place of GDI.
- Linux needs HarfBuzz and FriBidi to build.
- Children of a row or a column shrink when there is too little room. Set `.rigid` to keep a size.

### Known limits

- Screen readers can't read a window yet.
- Linux has no web view, and no screen recording on Wayland.
- Windows has no update in place, and its host has not run with a graphics card yet.

[Unreleased]: https://github.com/wess/vivid/compare/v0.1.0...HEAD
[0.1.0]: https://github.com/wess/vivid/releases/tag/v0.1.0
