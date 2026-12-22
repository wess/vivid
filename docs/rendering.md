# Painting and motion

Set paint values on nodes to draw fills, gradients, rounded rectangles, borders, shadows, images, and text. Vivid sends the resulting instances to the native renderer in one draw.

## Paint a surface

```c
VV_NODE(ui, parent, .width = VV_FILL, .height = 140,
    .radius = 10, .border = 1, .shadow = 8,
    .fill = VV_COLOR(0x263e37), .gradient = VV_COLOR(0x314035),
    .use_gradient = true, .outline = VV_COLOR(0x50675e),
    .shade = VV_RGBA(0x000000, 0.27f));
```

`VV_COLOR` makes an opaque color from an RGB literal. `VV_RGBA` takes an extra opacity argument. Enable `.use_gradient` to interpolate from `.fill` at the top to `.gradient` at the bottom. Text uses `.ink`, `.font_size`, and `.bold`. Use a positive `.radius` for rounded drawing. Tree clipping remains rectangular.

## Use an image

Pass RGBA8 pixels and a byte stride to `vivid_image` while building a view. Store the returned handle in the node's `.image` field. The atlas copies the pixels before the call returns.

```c
VividKey key = vivid_key("cover");
VividImage image = vivid_image(ui, key, 0, 0, NULL, 0);
if (!image.index) {
    image = vivid_image(ui, key, width, height, pixels, width * 4u);
}
VV_NODE(ui, parent, .role = VV_IMAGE, .label = "Cover art",
    .width = 240, .height = 160, .radius = 8, .image = image);
```

Resolve the handle on each view build. The same key reuses its first upload in the current atlas generation, so use a different key when the pixels change. Vivid accepts raw pixels here. If your input is a compressed image file, decode it before you call the library.

## Add a spring

```c
float position = vivid_spring(ui, vivid_key("drawer"), state->open ? 1.0f : 0.0f, 0.22f);
VV_NODE(ui, parent, .absolute = true,
    .x_fraction = position, .width = 42, .height = 22,
    .radius = 11, .fill = VV_COLOR(0x9ae1c2));
```

Use a stable nonzero key and choose a response in seconds. The first call starts at the target. Later target changes retain the animated value and velocity until the spring settles. Pass a response of zero for immediate motion. In a headless embed, pass a monotonic time in seconds to `vivid_frame`.

## Set budgets

`VividApp.nodes` and `VividApp.instances` default to 2,048 and 8,192. Set smaller values for a small app, or size them for your most complex visible view. One text node can emit many glyph instances. Images and glyphs share a 1,024 × 1,024 RGBA8 atlas. The native renderers upload changed atlas rows after the initial upload.

Check `vivid_stats(ui)` for usage, capacity errors, and the engine's CPU allocation estimate. The estimate covers Vivid's frame storage and atlas. OS and GPU allocations require separate measurements. Use [headless benchmarks](headless.md#measure-frame-construction) to measure your own view.
