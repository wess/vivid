# Work on Vivid

This page is for changes to Vivid itself. It explains the layout of the source, the checks to run before you share a change, and how to add a component.

## Find your way

| Path | Contents |
| --- | --- |
| `include/vivid.h`, `include/vivid/` | The public headers. Their comments are the contract. |
| `src/core`, `src/layout`, `src/paint`, `src/text`, `src/input`, `src/editor` | The engine. It needs no window. |
| `src/platform`, `src/gpu` | The hosts for macOS, Windows, X11 and Wayland, and the renderers. |
| `src/kit`, `include/vivid/kit/` | The components, one folder for each area. |
| `tools/vv` | The translator for `.vv` files. |
| `tests`, `examples` | Tests in C, KitchenSink, and the gallery with every component. |

File names are lowercase letters only. Keep one component or helper in a file. Leave out comments that repeat the code. Write one line where a system or a protocol has a trap that the code doesn't show.

## Run the checks

```sh
goose check
goose sanitize
sh tools/check threads
```

| Command | What it runs |
| --- | --- |
| `goose check`, or `sh tools/check` | Every test, every page of the gallery in both themes, random input, random damaged files, and the same views in C and in `.vv`. |
| `goose sanitize` | The tests again with AddressSanitizer and UndefinedBehaviorSanitizer. |
| `sh tools/check threads` | The tests again with ThreadSanitizer. |

A failure doesn't stop the other tests. The names of all that failed stand at the end, after `Failed:`. The script uses `tools/build` when Goose isn't installed, such as on Windows.

| Variable | Purpose |
| --- | --- |
| `VIVID_CC` | The compiler. The one that comes with macOS can't find leaks, so use LLVM from Homebrew there. |
| `VIVID_CFLAGS`, `VIVID_LDFLAGS` | More flags for the compiler and the linker. |
| `VIVID_ROUNDS` | How many random rounds the gallery and the fuzz targets run. 300 by default. |

The gallery check fails when text is hard to read, or when a control has no label or can't be reached from the keyboard. To see every finding, run `./build/test/release/gallery list` after a check.

`.github/workflows/check.yml` runs all three kinds on macOS and Linux, and the first one on Windows.

## Look at the components

```sh
goose gallery
./examples/gallery/build/release/Gallery
```

To find out what a change does to the look of every component, take pictures before and after:

```sh
bun tools/shots.ts build/shots/before
# Make the change, then build the gallery again.
goose gallery
bun tools/shots.ts build/shots/after --against build/shots/before
```

Each page is drawn light and dark, at one and two pixels for each point. The command lists the pictures that differ, marks the differences in `build/shots/after/changes`, and ends with exit code 1 if there are any. Fonts differ between systems, so compare pictures from the same machine only.

For a pull request, the Check workflow draws both sides on one machine and fails when a picture differs. If the new look is what you want, give the pull request the label `looks`. The marked pictures are in its `changes` file either way. The command also fails when a component isn't in the gallery, so add new ones there.

## Add, move or remove a source file

```sh
bun tools/units.ts
```

Goose compiles at most 256 files, and Vivid has more. This script groups the files under `src` into the units in `units/`, where one file includes several others, and lists them in `goose.yaml`. Files whose private names clash go into different units. Run it again when a private name clashes with one in the same unit. Don't edit the units.

| Script | Run it after a change to | Writes |
| --- | --- | --- |
| `bun tools/units.ts` | The list of source files | `units/`, `goose.yaml` |
| `bun tools/schema.ts` | A header in `include/vivid/kit` | `tools/vv/kit.c`, the elements of `.vv` files |
| `bun tools/icons.ts` | `assets/lucide` | `src/kit/icon/font.c`, `src/kit/icon/names.c` |
| `sh tools/shaders` | The Vulkan shaders. It needs `glslangValidator`. | `src/gpu/spirv.h` |

`goose check` fails when the units or the elements are out of date.

## Add a component

Declare it in the header of its area. Every member that is zero selects a default, and the comment says which.

```c
/* A short text in a tinted box. */
typedef struct {
    VV_BOX;
    const char *label;
    VividColor color; /* VV_ACCENT by default. */
    VividScale size;  /* VV_SM by default. */
} VividStamp;
VividId vivid_stamp(Vivid *ui, VividId parent, VividStamp p);
#define Stamp(...) VV_MAKE_TEXT(vivid_stamp, VividStamp, label, __VA_ARGS__)
```

Write it in a file of its own, such as `src/kit/text/stamp.c`:

```c
#include "../kit.h"

VividId vivid_stamp(Vivid *ui, VividId parent, VividStamp p) {
    const VividTheme *t = vivid_theme(ui);
    const VvSurface s = vv_surface(t, p.color, VV_LIGHT);
    VividNode n = {.id = VV_KEYED(ui, parent, p, p.label), .padding = vv_space(t, p.size, VV_SM) / 2,
                   .radius = vv_corner(t, VV_SCALE_AUTO), .fill = s.fill};
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    vivid_node(ui, id, vv_line(t, p.label, vv_letters(t, p.size, VV_SM), s.ink));
    return id;
}
```

1. Give a component that sends events the `VV_SEND` members. Use `VV_CONTROL` for one interactive node, and a `VvWire` with `vv_send` for several.
2. Leave values, such as text or a selection, to the application. Keep only short-lived state, such as an open list, in `vivid_state`.
3. Handlers run after the view returned. Copy what they need with `vivid_copy`, `vv_options` or `vv_items`.
4. Take every color, size and font from the theme.
5. Add it to a page of the gallery and to the tests of its area in `tests/kit`.
6. Add it to the list in `docs/components.md`. `bun site/check.ts` fails without that.
7. Run the scripts above, then the checks.

`src/kit/readme.md` has the complete rules, also for the keyboard and for popups.

## Fuzz a parser

`tests/fuzz` has targets for Markdown, highlighted source code, SVG drawings and keys. `goose check` runs them with a small driver, so they need no special compiler. For a longer run, build the library and one target with a Clang that has libFuzzer:

```sh
export VIVID_CC=/opt/homebrew/opt/llvm/bin/clang
VIVID_CFLAGS='-g -O1 -fsanitize=fuzzer-no-link,address,undefined' sh tools/build
$VIVID_CC -std=c11 -g -O1 -fsanitize=fuzzer,address,undefined -D_GNU_SOURCE -I. -Iinclude \
    tests/fuzz/markdown.c build/release/libvivid.a $(sh tools/platform libs) -o build/fuzzmarkdown
mkdir -p build/corpus
./build/fuzzmarkdown -runs=100000 build/corpus
```

A crash leaves the document that caused it in a file. Pass that file to the program to repeat it. `tests/fuzz/image.c` damages pictures at random, and takes a number of rounds and a seed.

## Change the manual

The pages are in `docs`, and the site is made from them.

```sh
bun site/build.ts
bun site/check.ts
```

The check fails for a broken link, a component that is missing from the list, or a source archive without its build files. Vivid contains work by others, so keep `notices.md` complete when you add a font, icons or code from elsewhere.
