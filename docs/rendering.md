# Painting

Set paint values on nodes to draw fills, gradients, rounded rectangles, borders, shadows, images, and text. The examples use direct node calls. The same members work in [C blocks and `.vv` files](views.md).

## Paint a surface

```c
VV_NODE(ui, parent, .width = VV_FILL, .height = 140,
    .radius = 10, .border = 1, .shadow = 8,
    .fill = VV_COLOR(0x263e37), .gradient = VV_COLOR(0x314035),
    .use_gradient = true, .outline = VV_COLOR(0x50675e),
    .shade = VV_RGBA(0x000000, 0.27f));
```

`VV_COLOR` makes an opaque color from an RGB literal. `VV_RGBA` takes an extra opacity argument. Enable `.use_gradient` to interpolate from `.fill` at the top to `.gradient` at the bottom.

| Member | Effect |
| --- | --- |
| `.gradient_angle` | Turns the gradient, in degrees. |
| `.corners`, `.borders` | A radius for each corner and a border for each side. They add to `.radius` and `.border`. |
| `.dashed` | Draws the border with dashes, also around round corners. |
| `.hatch` | Fills with diagonal stripes of this width. |
| `.shadow_x`, `.shadow_y`, `.spread` | Move and grow the shadow. |
| `.fade` | Makes the node and its children transparent, from 0 for visible to 1 for gone. |
| `.hidden` | Keeps the place and draws nothing. |

A few settings that most nodes don't need sit in `.look`: several shadows, where a gradient starts and ends, blending in Oklab, the space between stripes, and the zoom of an image.

```c
const VividShadow shadows[] = {
    {.y = 1, .blur = 2, .color = VV_RGBA(0x000000, 0.3f)},
    {.y = 8, .blur = 24, .color = VV_RGBA(0x000000, 0.2f)},
};
Column(.width = 240, .height = 120, .radius = 12, .fill = VV_COLOR(0x2f6fed),
       .gradient = VV_COLOR(0x9ae1c2), .use_gradient = true,
       .look = &(VividLook){.shadows = shadows, .shadow_count = 2, .gradient_end = 0.8f, .oklab = true}) {}
```

Text uses `.ink`, `.font`, `.font_size`, `.weight`, `.bold` and `.italic`. Set `.wrap` for more than one line, and `.spans` for different styles in one text. `.clip` cuts at a rectangle, also when the corners are round.

### Choose a font

`.font` takes the name of a family, or a list of names. The first family that exists draws the text, and the ones after it draw the characters that it lacks. The system's own fonts cover the rest. `sans-serif`, `serif` and `monospace` exist on every system.

```c
Text("0123456789", .font = "Inter, Helvetica Neue, sans-serif", .features = "tnum ss01 -calt cv02=3");
```

`.features` turns OpenType features on and off by their tags. `tnum` gives digits of equal width, `-calt` switches off a feature that a font uses on its own, and `cv02=3` picks a variant. A tag that the font doesn't have does nothing.

`vivid_font` adds a font from memory. Add each weight of a family as a file of its own, or one variable font. `vivid_font_exists` tells whether a family is there, `vivid_font_metrics` returns the ascent, the cap height and the other measures of a font, and `vivid_text_ink` returns the box that the glyphs cover.

## Use an image

Pass RGBA pixels and the bytes in each row to `vivid_image` while building a view. Put the handle that it returns in the node's `.image` member. Vivid copies the pixels.

```c
VividKey key = vivid_key("cover");
VividImage image = vivid_image(ui, key, 0, 0, NULL, 0);
if (!image.index) {
    image = vivid_image(ui, key, width, height, pixels, width * 4u);
}
VV_NODE(ui, parent, .role = VV_IMAGE, .label = "Cover art",
    .width = 240, .height = 160, .radius = 8, .image = image);
```

Ask for the handle in each view build. The same key keeps its first pixels, so call `vivid_image_update` when they change. `vivid_image_drop` forgets them.

For PNG, JPEG or SVG files, use the `Picture` component, which loads in the background. See [Pictures, video and web pages](media.md).

## Draw your own

Give a node a `.paint` function to draw what nodes can't: diagonal lines, curves, arcs and paths. It gets the place of the node, in points of the window.

```c
static void dial(Vivid *ui, VividRect r, void *context) {
    const float *share = context;
    const VividPoint center = {r.x + r.w / 2, r.y + r.h / 2};
    vivid_draw_arc(ui, center, r.w / 2, 6, 0, 360, VV_RGBA(0x9ae1c2, 0.2f));
    vivid_draw_arc(ui, center, r.w / 2, 6, 0, 360 * *share, VV_COLOR(0x9ae1c2));
}
```

```c
Column(.width = 64, .height = 64, .role = VV_CANVAS, .label = "Disk use", .paint = dial,
       .paint_context = vivid_copy(ui, &share, sizeof(share)));
```

Vivid calls it while it paints the frame, so the context has to last that long. `vivid_copy` gives you memory that does. Don't add nodes or change your state there. [vivid/draw.h](../include/vivid/draw.h) lists the shapes.

A drawing without a size of its own takes what its parent gives it. If its height follows from its width, as with tiles that wrap, add a `.measure` function. It gets the same context:

```c
static VividSize tiles(Vivid *ui, VividSize room, void *context) {
    const float count = *(const float *)context, across = fmaxf(floorf(room.w / 20), 1);
    return (VividSize){fminf(count, across) * 20, ceilf(count / across) * 20};
}
```

The width in `room` is zero when Vivid asks for the least that the drawing needs. The function can run several times in a frame, so keep it cheap.

For any other shape, build a path with `vivid_path()`. It has lines, curves, arcs and polygons, and `vivid_path_svg` reads the path data of an SVG file. `vivid_path_rotate`, `_scale`, `_translate` and `_transform` move what the path has so far. Then draw it in a paint function:

```c
vivid_draw_path(ui, star, (VividPathStyle){.at = {bounds.x, bounds.y}, .fill = VV_COLOR(0xffb84d)});
vivid_draw_path(ui, star, (VividPathStyle){.at = {bounds.x, bounds.y}, .fill = VV_COLOR(0x7a4b00),
    .width = 2, .cap = VV_CAP_ROUND, .join = VV_JOIN_ROUND, .dashes = (float[]){6, 4}, .dash_count = 2});
```

A width of zero fills the path, and any other width draws its outline. Keep the path in your state and free it with `vivid_path_free`. Vivid draws an unchanged path again from its cache.

For a value that moves, use the springs and animations in [Motion](motion.md).

## Know the limits

Each node, glyph, image and box becomes an instance for the GPU. `VividApp.nodes` and `VividApp.instances` set the most that a frame may have. Zero selects 65,536 and 262,144, which is enough for most apps. Memory grows only as a view needs it.

Glyphs and images share an atlas that starts at 512 by 512 pixels and grows to 4,096. When a frame needs more, `vivid_stats(ui).overflow` is true and something was left out. See [Performance](performance.md#know-the-limits) for all limits and ways to measure.
