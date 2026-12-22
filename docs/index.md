# Vivid manual

Vivid is a C11 library for desktop interfaces. Build a tree from your application's state, handle input in an update function, and run the same view in a native window or headlessly.

## Start with an app

[Build a counter](tutorial.md) starts with an empty Goose project and ends with a working button, a native window, and a headless test. If you already have a C project, follow [Install with Goose](install.md) to add Vivid to its manifest. Use the [platform setup guide](platforms.md) to install your compiler and system libraries first.

## How a frame works

1. Your view emits nodes with `VV_NODE` and `VV_TEXT`. Each node describes its size, paint, and interaction.
2. Vivid measures and places the tree, then creates draw instances for boxes, glyphs, and images.
3. The native renderer sends the instances to the GPU. The headless renderer can draw the same instances into a PNG.
4. Pointer and keyboard events reach your update function. When you change state, return `true` to request another frame. Active springs also request frames.

You own your application state. Vivid owns the window loop, focus and pointer routing, frame storage, and the glyph and image atlas.

## Find a chapter

| If you want to | Read |
| --- | --- |
| Build the example and try the controls | [Tour KitchenSink](kitchen.md) |
| Compose rows, columns, grids, and overlays | [Views and layout](views.md) |
| Route actions or manage focus and text input | [Input and state](input.md) |
| Add a gradient, an RGBA image, or a spring | [Painting and motion](rendering.md) |
| Capture a PNG or test an interaction from a shell | [Headless tools](headless.md) |
| Look up a public type, macro, or function | [C API](api.md) |
| Diagnose a build or window launch | [Troubleshooting](troubleshooting.md) |

## Supported surface

The desktop hosts are AppKit/Metal, Win32/Direct3D 12, and Vulkan on X11 or Wayland. The text pipeline uses system glyph rasterizers and supports basic UTF-8 editing. The headless tree exposes semantic roles and labels for scripted tests. Screen-reader bridges, full shaping and rich editing, and mobile and browser hosts are future work.
