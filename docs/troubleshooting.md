# Troubleshooting

Start by checking whether a failure happens at compile time, at link time, in the headless view, or during native window creation.

## Goose cannot compile the dependency

- Confirm that the source dependency contains `goose.yaml` and `include/vivid.h`. If you used the source archive, extract it into the directory named by the path dependency.
- Run Goose in the application root. The `build.cflags` shell substitution must point to the dependency's actual `tools/platform` script.
- On Linux, run `pkg-config --cflags fontconfig freetype2 vulkan x11` to see which development package is missing.
- On Windows, make sure the selected C compiler and `ar` produce the same target format and architecture. Clear or isolate stale build output when switching targets.

## Symbols are missing at link time

Add `$(sh libs/vivid/tools/platform libs)` to the application's `build.ldflags` when Vivid is a local path. Use `packages/vivid` for a Git dependency. macOS framework symbols, Vulkan or X11 imports, and Direct3D symbols come from that list.

If you moved the checkout, update both substitutions and the dependency path. Keep these paths relative to the application's manifest directory.

## The app cannot open a window

Run the executable with `--tree -` to separate view construction from window or GPU initialization.

- On macOS, use an active graphical session with a Metal-capable device.
- On Windows, check that the guest or machine has a working Direct3D 12 device or software adapter.
- On Linux, check `DISPLAY` or `WAYLAND_DISPLAY` and start the app from the desktop session. If the Vulkan loader finds no device, check your driver installation. For an X11-only build, set `VIVID_WAYLAND=0` during compilation.

## A headless control cannot be found

Dump the tree at the same size as your script. Check the exact key, whether the element has an action, whether it is inside its clip, and whether you disabled it. If a scroll container clips the element, send a `--wheel` event before `--focus` or `--press`.

## A frame exceeds capacity

Read the node, instance, and glyph counts from `--bench` or `vivid_stats`. A dense label can generate many draw instances even though it is one node. Increase the matching `VividApp` budget, reduce the number of visible items, or use fewer image variants. A fixed-capacity atlas can fit more glyphs when the app uses a smaller set of font sizes and avoids reuploading an image under new keys.

For a failed PNG, also check the output directory and the physical dimension after multiplying the logical size by the scale.
