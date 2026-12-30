# Troubleshooting

Start by checking whether a failure happens at compile time, at link time, in the headless view, or during native window creation.

## Goose cannot compile the dependency

- Confirm that the source dependency contains `goose.yaml` and `include/vivid.h`. If you used the source archive, extract it into the directory named by the path dependency.
- Run Goose in the application root. The `build.cflags` shell substitution must point to the dependency's actual `tools/platform` script.
- On Linux, run `pkg-config --cflags fontconfig freetype2 harfbuzz fribidi vulkan x11` to see which development package is missing.
- On Windows, make sure the selected C compiler and `ar` produce the same target format and architecture. Clear or isolate stale build output when switching targets.

## A .vv view does not build

- If the linker can't find a function from a `.vv` file, check that `goose --version` prints 0.3.0 or later. Goose 0.2.0 can't build these views, including the one in KitchenSink.
- If the version is right, add the [plugin entry](install.md#enable-vv-views) to the application's own manifest. Goose ignores plugins declared by a dependency.
- If the compiler reports that `parent` is undeclared, include `<vivid/layout.h>`.
- If it reports that `ui` is undeclared, name the `Vivid *` argument `ui`.

## Symbols are missing at link time

Add `$(sh libs/vivid/tools/platform libs)` to the application's `build.ldflags` when Vivid is a local path. Use `packages/vivid` for a Git dependency. The macOS frameworks, the Linux libraries and the Windows imports come from that list.

If you moved the checkout, update both substitutions and the dependency path. Keep these paths relative to the application's manifest directory.

## The app cannot open a window

Run the executable with `--tree -` to separate view construction from window or GPU initialization.

- On macOS, use an active graphical session with a Metal-capable device.
- On Windows, check that the machine has a Direct3D 12 device or the software adapter of Windows.
- On Linux, check `DISPLAY` or `WAYLAND_DISPLAY` and start the app from the desktop session. If the Vulkan loader finds no device, check your driver installation. If a Wayland session shows an X11 window, the build didn't find the [Wayland packages](platforms.md#linux). To leave Wayland out, set `VIVID_WAYLAND=0` during the build.

## Text or a control doesn't show

- `Text`, `Button` and `Textbox` are white unless you set `.ink`, so they vanish on a light page. Use `Label` and the other [components](components.md), or set the ink.
- If a node has no size, look at its parent. A child with `VV_FILL` in a parent without a size has nothing to fill. Icons that become narrow need [`.rigid`](views.md#size-a-node).
- An empty box in the place of a letter means that no installed font has it.
- A picture from an address needs a [fetcher](background.md#allow-downloads).

Turn on `DevTools` to see the boxes of a view, and what it says about contrast, labels and keys. See [Performance](performance.md#measure-a-view).

## A control acts strangely

- If two controls share their focus, their open list or their animation, they share a key. Two controls with the same label in the same place do this. Give each a [`.key`](components.md#give-keys).
- If nothing changes after a press, check that the component has an `.action`, and that your update stores the value and returns true.
- If a list always has its first entry selected, set `.selected = VV_NO_OPTION`.
- If the app never comes to rest, look for a `vivid_animate` in your view that runs in every frame.

## A headless control cannot be found

Dump the tree at the same size as your script. Check the exact key or label, whether the element has an action, whether it is inside its clip, and whether you disabled it. If a scroll container clips the element, send a `--wheel` event before `--focus` or `--press`. If your app does something on `VV_READY`, a headless run [doesn't do it](headless.md#know-what-is-different).

## A frame exceeds capacity

A headless run ends with `Vivid frame capacity exceeded`. A window prints `Vivid: a window reached a limit and left something out` once, and goes on. In both, `vivid_stats(ui).overflow` is true. Read the counts of nodes, instances and glyphs from `--bench` or `vivid_stats`, and compare them with the [limits](performance.md#know-the-limits). If you set `VividApp.nodes` or `.instances`, raise them. Otherwise build fewer nodes: a `VirtualList` or `TableView` builds only the rows on the screen. Nesting deeper than 128 nodes counts as well.

For a failed PNG, also check the output directory and the physical dimension after multiplying the logical size by the scale.
