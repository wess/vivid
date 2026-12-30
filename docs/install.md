# Install with Goose

Add Vivid as a source dependency in your application's `goose.yaml`. Goose exposes `<vivid.h>`, compiles the library, and links it into your executable.

## Install the tools

Use the [platform setup guide](platforms.md) for the system SDK and libraries. For the commands below, use Goose 0.3.0 or later. KitchenSink and the optional `.vv` views require that version. On macOS, you can install it with Homebrew.

```sh
brew tap wess/goose https://github.com/wess/goose.git
brew install wess/goose/goose
goose --version
```

If you have the Goose checkout in `~/Desktop/goose`, you can build it and put its executable on your path instead.

```sh
make -C "$HOME/Desktop/goose" -j4
export PATH="$HOME/Desktop/goose/build:$PATH"
goose --version
```

For a fresh checkout, see the [Goose project](https://github.com/wess/goose). Goose doesn't run on Windows. [Platform setup](platforms.md#windows) shows how to build there without it.

## Install from the source archive

[Download the Vivid source](../downloads/vivid.tar.gz). The archive contains the C library, the Goose manifest, the platform flag script, the `.vv` translator, KitchenSink and the gallery. Save it at the root of your C project, then unpack it.

```sh
mkdir -p libs/vivid
tar -xzf vivid.tar.gz -C libs/vivid
```

Merge these entries into your application's manifest. Keep your existing project name, source list, includes, and build flags. Add the shell substitutions to the application's flags even when it already uses a local static library.

```yaml
build:
  cc: "${VIVID_CC:-cc}"
  cflags: "-std=c11 -D_POSIX_C_SOURCE=200809L $(sh libs/vivid/tools/platform cflags)"
  ldflags: "$(sh libs/vivid/tools/platform libs)"

dependencies:
  vivid:
    path: libs/vivid
```

Goose takes the header path from Vivid's manifest. The application manifest supplies the native compile and linker flags because Goose uses the application's compiler settings when it compiles the dependency. The flags script detects your platform, and on Linux it uses `pkg-config` to find the development headers and libraries.

## Add a Git dependency

Set `VIVID_REPO` to the Git URL of your Vivid checkout. You can use a hosted repository or a mirror you control. Run this in the application root after `goose init` or `goose new`.

```sh
goose add "$VIVID_REPO" --name vivid
```

Goose clones the dependency to `packages/vivid`, adds the manifest entry, and records the revision in `goose.lock`. Replace any existing local-path dependency with the Git entry and point the flag substitutions to the package directory.

```yaml
build:
  cc: "${VIVID_CC:-cc}"
  cflags: "-std=c11 -D_POSIX_C_SOURCE=200809L $(sh packages/vivid/tools/platform cflags)"
  ldflags: "$(sh packages/vivid/tools/platform libs)"
```

Pass `--version` followed by a tag or branch if your repository provides one. Keep `goose.lock` with the application to preserve the resolved Git revision. For an offline build, use a populated local path such as `libs/vivid`. [Goose dependency guide](https://github.com/wess/goose/blob/main/docs/packagemanager/dependencies.md)

## Enable .vv views

Skip this step if you write views in C. Otherwise, add this plugin to the application's manifest to write views in [`.vv` files](views.md#write-a-view-in-a-vv-file). Use `packages/vivid` for a Git dependency. Goose reads plugins from the project it builds, so each application needs its own entry.

```yaml
plugins:
  views:
    ext: ".vv"
    command: "sh libs/vivid/tools/view"
```

The script compiles the translator with `cc` on first use and keeps it in Vivid's `build/tools` directory. Set `VIVID_HOSTCC` to use another compiler.

## Build and install your application

Include `<vivid.h>`, `<vivid/layout.h>` for block elements, or `<vivid/kit.h>` for the [components](components.md). Connect your view and update functions in a `VividApp`, then build your app. See [Build a counter](tutorial.md) for a complete file you can paste into `src/main.c`.

```sh
goose build --release
goose run --release
```

To place the compiled application in your own `bin` directory, run this from the **application** project.

```sh
goose install --prefix "$HOME/.local"
```

Goose installs the executable at `$HOME/.local/bin/<project-name>`. When you ship your app, [pass on the notices](security.md#pass-on-the-notices). To add Vivid to another project, give that project's manifest its own dependency entry.
