# Pictures, video and web pages

The kit shows icons, pictures, SVG drawings, video frames and web pages. This page explains where each one comes from, what it needs and which systems support it.

## Show an icon

```c
Icon("folder", .size = 20, .color = VV_DIMMED);
ActionIcon("trash-2", .label = "Delete the note", .action = DELETE);
```

Icons are part of the library and have the names of the [Lucide](https://lucide.dev/icons) set. They are drawn from vector outlines, so they stay sharp at any size. An unknown name draws nothing. An icon that stands alone needs a `.label`.

## Show a picture

```c
Picture(.file = "/Users/me/Pictures/harbor.jpg", .label = "Boats in the harbor",
        .width = 320, .height = 200, .radius = VV_MD);
Picture(.url = "https://example.com/avatar.png", .label = "Ada", .width = 40,
        .aspect = 1, .circle = true, .fallback = "user");
```

| Source | Notes |
| --- | --- |
| `.file` | A path. |
| `.url` | Needs a [fetcher](background.md#allow-downloads). Without one, the fallback shows. |
| `.data`, `.bytes` | A file in memory. It must stay valid and unchanged while the picture shows. |
| `.svg` | The text of an SVG drawing. |
| `.image` | A handle from `vivid_image` or another call that made one. |

Files, URLs and data load on a background thread. The place is empty at first and pulses if loading takes longer than a moment. When one side has no size, the picture keeps its proportions. `.aspect` holds the place until the size is known, so the page doesn't jump. A file or a download may have at most 128 MB, and a picture at most 8,192 pixels on a side.

If a picture can't be shown, Vivid draws the `.fallback` icon, or the block after the component if there is one. It doesn't try again until the source changes or `vivid_image_drop` forgets it.

GIF, APNG and WebP animations play while they are on the screen. `.still` shows the first frame only, and so does a system that asks for less motion.

The system decodes the files. PNG, JPEG, GIF and TIFF work everywhere. Other formats, such as WebP, depend on the decoders that are installed on Windows and Linux. `vivid_picture_file` and `vivid_picture_data` decode on the main thread and return a handle, which suits small files at the start.

## Show an SVG drawing

`Picture` draws an SVG at the size of its place, and again when that size changes. A drawing that uses only `currentColor`, or names no color, takes the color you give it with `.color`. In a drawing with other colors, those two are black.

```c
static const char wave[] = "<svg viewBox=\"0 0 24 24\"><path d=\"M2 12q5-8 10 0t10 0\" "
    "fill=\"none\" stroke=\"currentColor\" stroke-width=\"2\"/></svg>";

Picture(.svg = wave, .label = "Wave", .width = 48, .color = VV_ACCENT);
```

Vivid draws the static parts of SVG: shapes, strokes with dashes, gradients, patterns, markers, masks, clip paths, filters, blend modes, style sheets, symbols, embedded pictures and text. Compressed `.svgz` data works too. Animation and scripts do nothing, and Vivid never loads anything from outside the file.

Text uses the fonts of the system and those from `vivid_font`, so it can look different on another computer. Convert it to paths before you export if the shapes of the letters matter, as in a logo.

A drawing may be at most 2,046 pixels on a side. A document that takes too much work or memory shows what was drawn until then. It gets about a tenth of a second on a current computer.

## Show video

Vivid doesn't decode video files. It takes the frames that a decoder or a camera gives you. Make one feed for each video, send frames from any thread, and show it with `VideoView`.

```c
static void decoded(VividFeed *feed, const uint8_t *y, const uint8_t *u, const uint8_t *v) {
    vivid_feed_send(feed, &(VividFrameData){.format = VV_PIXELS_I420, .width = 1280, .height = 720,
                                            .planes = {y, u, v}, .bt709 = true});
}

VideoView(state->feed, .key = "camera", .label = "Camera", .placeholder = "Camera is off");
```

A feed holds only the newest frame, so a slow window drops frames and doesn't fall behind. It takes RGBA, BGRA, I420 and NV12, with at most 8,192 pixels on a side, and copies what you send. `vivid_feed_stats` counts the frames that were sent, shown and dropped. For a second thread, make another handle with `vivid_feed_share`.

`GpuView` draws thousands of images and rectangles in one node, such as the tiles of a map or a board.

## Record a screen

`vivid_capture` films a display into a feed.

```c
if (event.action == SHARE && vivid_capture_available(event.ui)) {
    state->feed = vivid_feed();
    state->capture = vivid_capture(event.ui, state->feed,
        (VividCaptureOptions){.rate = 15, .width = 1280, .action = SHARED});
}
if (event.action == SHARED && vivid_capture_stage(state->capture) == VV_CAPTURE_REFUSED)
    state->message = "Allow screen recording in System Settings.";
```

On macOS the system asks for permission the first time, and shows that a recording runs. A `VV_MESSAGE` with your action tells you when the stage changes. Call `vivid_capture_stop` when you are done. No frame reaches the feed after it returns, and the feed keeps its last picture.

## Show a web page

A `VividWeb` is a page that your app owns. `WebView` shows it. The page keeps running while no view shows it.

```c
state->web = vivid_web((VividWebOptions){.folder = "/opt/notes/help", .action = PAGE});

WebView(state->web, .key = "help", .label = "Help", .height = 400,
        .placeholder = "Open the help on the website.");
```

| Source | Notes |
| --- | --- |
| `.url` | An `https`, `http` or `file` address. |
| `.folder`, `.entry` | Your own files, served to the page as `vivid://localhost/`. Links can't leave the folder, and files that start with a dot stay hidden. |
| `.html` | A page in memory. |

The page can send text with `vivid.postMessage(text)`, which arrives as a `VV_WEB` event with `VV_WEB_MESSAGE` in `index`. Any page can do that, also one that a link led to. Decide by the `origin` in the status whether you trust a message, and compare all of it. Don't use `url` for this, because the page may have gone somewhere else after it sent the message.

```c
if (event.kind == VV_WEB && event.index == VV_WEB_MESSAGE &&
    !strcmp(vivid_web_status(state->web).origin, "vivid://localhost"))
    vivid_web_run(state->web, "document.title = 'Received'");
```

The origin is set while you handle the message, and it is empty for a page from `.html`. While a new page loads slowly, `url` and `origin` stay those of the page that still shows.

A link that wants a new window, or that opens another program, arrives as `VV_WEB_LINK`. Nothing opens unless you call `vivid_open_url`. Set `.forgetful` to keep cookies in memory only.

## Know what each system supports

| Feature | macOS | Windows | Linux |
| --- | --- | --- | --- |
| Icons, SVG, video feeds | Yes | Yes | Yes |
| Pictures | ImageIO | Windows Imaging Component | gdk-pixbuf, loaded at run time |
| Web pages | WebKit | WebView2, if its runtime is installed | No. The placeholder shows. |
| Screen capture | Yes | Yes | X11 only. Not on Wayland. |

Ask with `vivid_web_available(ui)` and `vivid_capture_available(ui)` instead of checking for a system. Both are false in headless runs.
