# Vivid

Vivid is a C11 desktop UI library. Describe views with C blocks, handle input in an update function, and build with Goose. It comes with about 150 components, themes, forms, animation, and editors for text, code and Markdown.

Vivid uses the window and graphics APIs of each platform. It makes no network requests on its own. An app allows them when it starts the updater, sets a fetcher for pictures, or shows a web page.

| Platform | Windowing | Renderer | Text |
| --- | --- | --- | --- |
| macOS | AppKit through the C Objective-C runtime API | Metal | Core Text and Core Graphics |
| Windows 10/11 | Win32 | Direct3D 12 and DXGI | DirectWrite |
| Linux | Wayland or X11 | Vulkan | HarfBuzz, FriBidi, FreeType and Fontconfig |

## Build KitchenSink

Put Goose 0.3.0 or later on your path. Follow [platform setup](docs/platforms.md) for the compiler and system libraries.

```sh
export PATH="$HOME/Desktop/goose/build:$PATH"
goose kitchen
./examples/kitchensink/build/release/KitchenSink
goose check
```

KitchenSink shows the engine: layouts, controls, springs, images, scrolling, and a stress scene with 1,000 particles. See [the example guide](docs/kitchen.md) for a source map. To see every component, run `goose gallery` and then `./examples/gallery/build/release/Gallery`.

## Add Vivid to a C project

Follow [Install with Goose](docs/install.md) to add Vivid as a local or Git dependency. [Build a counter](docs/tutorial.md) walks through a complete program. The public API is in [vivid.h](include/vivid.h). [vivid/layout.h](include/vivid/layout.h) adds block elements, and [vivid/kit.h](include/vivid/kit.h) adds the components. The [C API page](docs/api.md) is a map of all headers.

## Write a view

```c
#include <vivid/layout.h>

static void view(Vivid *ui, const void *data) {
    const State *state = data;
    Column(.width = VV_FILL, .gap = 12, .padding = 24) {
        Text("Tracks", .font_size = 23, .bold = true);
        if (state->dirty) Text("Unsaved", .font_size = 11);
    }
}
```

You can also write views in `.vv` files, which Goose 0.3.0 or later lowers to C. This is optional, and it takes one [plugin entry](docs/install.md#enable-vv-views) in your application's manifest.

```c
column(width: fill, gap: 12, padding: 24) {
    text("Tracks", size: 23, bold);
    if (state->dirty) text("Unsaved", size: 11);
}
```

[Views and layout](docs/views.md) covers both forms and direct node calls.

## Use components

```c
#include <vivid/kit.h>

static void view(Vivid *ui, const void *data) {
    const State *state = data;
    Column(.width = VV_FILL, .height = VV_FILL, .padding = 24, .gap = 12, .fill = vivid_theme(ui)->body) {
        Title("Tracks", .order = 3);
        ToggleSwitch("Shuffle", .checked = state->shuffle, .action = SHUFFLE);
        PushButton("Play all", .icon = "play", .action = PLAY);
    }
}
```

[Components](docs/components.md) lists all of them. They follow a [theme](docs/themes.md) in light and dark.

## Know what is missing

- No screen reader works with Vivid yet. Roles and labels are only in the headless tree.
- Linux has no web view, and no screen recording on Wayland.
- Windows can't install an update in place. Its host has run in a virtual machine, but not with a graphics card yet.

[The overview](docs/index.md#know-what-vivid-covers) and [the platform table](docs/platforms.md#know-what-each-system-has) have the details.

## Script a view

```sh
cd examples/kitchensink
./build/release/KitchenSink --size 570x650 --scale 2 \
  --press run --focus name --key end --text ' noir' \
  --tree build/view.json --png build/preview.png
```

See [headless tools](docs/headless.md) for the command-line options, the JSON tree, and CPU frame benchmarks.

## Build the manual

Use Bun 1.3.11 or later. The site build uses Bun's Markdown renderer and packages a source archive for the tutorial. It requires no package install.

```sh
bun site/build.ts
bun site/check.ts
python3 -m http.server 8080 --bind 127.0.0.1 --directory build/site
```

Open `http://127.0.0.1:8080`. On GitHub, choose **GitHub Actions** under **Settings → Pages → Build and deployment → Source**. The [Pages workflow](.github/workflows/pages.yml) builds and checks the site, then deploys from the repository's default branch. [GitHub Pages publishing settings](https://docs.github.com/en/pages/getting-started-with-github-pages/configuring-a-publishing-source-for-your-github-pages-site)

## Regenerate shaders

The checkout includes Vulkan shader bytecode. After changing the shared shading code or the GLSL source, run `sh tools/shaders` with `glslangValidator` on your path. The Metal and Direct3D hosts use their platform shader compilers.

## Work on Vivid

`goose check` runs the tests. [Work on Vivid](docs/develop.md) explains the source tree, the other checks and how to add a component. [The changelog](changelog.md) lists what is new.

## Pass on the notices

Vivid contains icons from Lucide and colors from Open Color. Their licenses ask you to include the text of [notices.md](notices.md) with your application. Vivid itself has no license file yet.
