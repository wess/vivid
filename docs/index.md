# Vivid manual

Vivid is a C11 library for desktop interfaces. Build a tree from your application's state, handle input in an update function, and run the same view in a native window or headlessly.

## Start with an app

[Build a counter](tutorial.md) starts with an empty Goose project and ends with a working button, a native window, and a headless test. If you already have a C project, follow [Install with Goose](install.md) to add Vivid to its manifest. Use the [platform setup guide](platforms.md) to install your compiler and system libraries first.

## How a frame works

1. Your view emits nodes with C blocks, an optional `.vv` file, or direct node calls. Each node describes its size, paint, and interaction.
2. Vivid measures and places the tree, then creates draw instances for boxes, glyphs, and images.
3. The native renderer sends the instances to the GPU. The headless renderer can draw the same instances into a PNG.
4. Events reach your update function. When you change state, return `true` to request another frame. Animations also request frames. Otherwise the app rests.

You own your application state. Vivid owns the window loop, focus and pointer routing, frame storage, and the glyph and image atlas.

## Find a chapter

| If you want to | Read |
| --- | --- |
| Build the example and try the controls | [Tour KitchenSink](kitchen.md) |
| Compose rows, columns, grids, and overlays | [Views and layout](views.md) |
| Write views in the optional `.vv` syntax | [Write a view in a .vv file](views.md#write-a-view-in-a-vv-file) |
| Use ready buttons, inputs, dialogs, tables and editors | [Components](components.md) |
| Change colors and support dark mode | [Themes](themes.md) |
| Handle events, focus, shortcuts and dropped files | [Input and state](input.md) |
| Open windows, add menus and use the clipboard | [Windows, menus and the clipboard](window.md) |
| Check what a user typed | [Forms](forms.md) |
| Draw gradients, images and shapes of your own | [Painting](rendering.md) |
| Animate a value, or show and hide something | [Motion](motion.md) |
| Show pictures, video or a web page | [Pictures, video and web pages](media.md) |
| Load data without blocking the window | [Background work](background.md) |
| Move an app from Rust | [Come from GPUI or Guise](porting.md) |
| Ship new versions of your app | [Updates](update.md) |
| Handle passwords and files from strangers | [Security](security.md) |
| Find out why a view is slow | [Performance](performance.md) |
| Capture a PNG or test an interaction from a shell | [Headless tools](headless.md) |
| Look up a public type, macro, or function | [C API](api.md) |
| Diagnose a build or window launch | [Troubleshooting](troubleshooting.md) |
| Change Vivid itself | [Work on Vivid](develop.md) |

## Know what Vivid covers

Vivid runs on macOS with Metal, on Windows with Direct3D 12, and on Linux with Vulkan on X11 or Wayland. It shapes text with the libraries of the system, including right-to-left scripts and color emoji. It has a text editor with undo and input methods, and about 150 components.

These parts are missing or incomplete:

- No screen reader works with it yet. Components have roles and labels, but only the headless tree shows them.
- Linux has no web view, no tray and no global menu bar. Screen recording there needs X11.
- Windows can't install an update in place. It opens the page of the release.
- The Windows host has run on Windows 11 in a virtual machine, but not with a graphics card yet.
- There are no hosts for phones or for the browser.

[Platform setup](platforms.md#know-what-each-system-has) compares the systems in detail.
