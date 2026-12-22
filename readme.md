# Vivid

Vivid is a C11 desktop UI library. Describe views with structs and macros, route input through an update function, and build with Goose. Vivid uses the platform's native window and graphics APIs and makes no runtime network requests.

| Platform | Windowing | Renderer | Glyphs |
| --- | --- | --- | --- |
| macOS | AppKit through the C Objective-C runtime API | Metal | Core Text and Core Graphics |
| Windows 10/11 | Win32 | Direct3D 12 and DXGI | GDI |
| Linux | Wayland or X11 | Vulkan | Fontconfig and FreeType |

## Build KitchenSink

Put Goose on your path. Follow [platform setup](docs/platforms.md) for the compiler and system libraries.

```sh
export PATH="$HOME/Desktop/goose/build:$PATH"
goose kitchen
./examples/kitchensink/build/release/KitchenSink
goose check
```

KitchenSink demonstrates layouts, interactive controls, springs, procedural imagery, scrolling, and a 1,000-particle stress scene. See [the example guide](docs/kitchen.md) for a source map.

## Add Vivid to a C project

Follow [Install with Goose](docs/install.md) to add Vivid as a local or Git dependency. [Build a counter](docs/tutorial.md) walks through a complete program. The public API is in [vivid.h](include/vivid.h).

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
