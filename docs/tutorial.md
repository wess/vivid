# Build a counter

Build a window with an Increment button. The same program will also run a button test from the shell and save a PNG without opening a window.

## Create the project

Check [Install with Goose](install.md) for Goose and [platform setup](platforms.md) for system packages. Download [the Vivid source archive](../downloads/vivid.tar.gz), [the counter manifest](../site/tutorial/goose.yaml), and [the complete C file](../site/tutorial/main.c). Keep the downloads together while you run these commands from that directory.

```sh
goose new counter
mkdir -p counter/libs/vivid
tar -xzf vivid.tar.gz -C counter/libs/vivid
cp goose.yaml counter/goose.yaml
cp counter.c counter/src/main.c
cd counter
```

Use the manifest and C listing below to inspect or paste each file. The project directory should contain `libs/vivid/include/vivid.h` after you unpack the archive.

## Write the manifest

<!-- include:manifest -->

The local dependency keeps this example self-contained. `VIVID_CC` lets you select a compiler while the platform script supplies its headers and linker inputs.

## Write the C file

<!-- include:program -->

The `State` struct owns the count. The view borrows it through `const void *`, formats a label, and returns the layout through calls to the builder. Stack strings such as `title` are safe here because Vivid copies each descriptor's strings.

The button's stable key, `increment`, identifies it across frames. Its numeric action, `INCREMENT`, determines what the update function does. The callback updates the count and returns `true` so Vivid redraws the label.

## Open the window

```sh
goose build --release
./build/release/counter
```

Click **Increment**. Press **Tab** to focus the button, then press **Enter** or **Space** to activate it. The executable name comes from `project.name`. Use `counter.exe` if your Windows toolchain added that suffix.

## Test it headlessly

```sh
./build/release/counter --press increment --press increment --tree build/counter.json --png build/counter.png
```

The JSON includes a label named `Count: 2`. The PNG shows the same counter state. For a smaller render, insert `--size 500x360 --scale 2` before the input commands. Read [Headless tools](headless.md) for pointer scripts, keyboard events, and benchmark flags.

## Add another action

Add a `RESET` value to the enum and emit a second button with its own `key`, `action`, and label. When a `VV_PRESS` arrives with that action, assign `(State){0}` and return `true`. Test the result with `--press increment --press reset --tree -`.

Wrap the two buttons in a node with `.flow = VV_ROW` and `.gap = 8` to place them beside one another. See [Views and layout](views.md) for sizing and alignment.
