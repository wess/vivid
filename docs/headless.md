# Headless tools

Every app that calls `vivid_run` can also run without a window. Use this to script an interaction, inspect the tree of a view, or save a picture. It needs no display server and no GPU, only the system's font library and at least one font.

## Run a script

```sh
./build/release/KitchenSink --size 570x650 --scale 2 \
  --press run --focus name --key end --text ' noir' \
  --tree build/tree.json --png build/scene.png
```

The options run in the order you give them, and Vivid builds a frame after each one. Set the size before the first click. At the end, Vivid lets animations finish and then writes the tree and the picture.

Pass `--tree -` for JSON on stdout. Messages and benchmark results go to stderr.

## Know the options

| Option | Action |
| --- | --- |
| `--size WIDTHxHEIGHT` | Set the size of the view in points. Each side can be at most 4,096. |
| `--scale N` | Set the pixels for each point, from 1 to 4. |
| `--press KEY` | Press a visible, enabled control. |
| `--focus KEY` | Focus a visible, enabled control. |
| `--text TEXT` | Type into the control with the focus. |
| `--key KEYS` | Press one or more keys, separated by spaces, such as `"cmd-a delete"`. |
| `--pointer X,Y` | Click at a point. |
| `--hover X,Y` | Move the pointer to a point. |
| `--menu X,Y` | Click with the secondary button. |
| `--drag X,Y,X,Y` | Press at the first point, move to the second, and let go. |
| `--wheel X,Y,DELTA` | Scroll at a point. A positive delta scrolls down. |
| `--clipboard TEXT` | Fill the clipboard of this run. |
| `--appearance dark` or `light` | Set the appearance of the system. It is dark otherwise. |
| `--wait N` | Let N seconds pass, up to 3,600. Timers and animations run, but you don't wait for them. |
| `--tree FILE` | Write the tree as JSON. |
| `--png FILE` | Write a picture. Each side can be at most 4,096 pixels after scaling. |
| `--bench N` | Build N more frames, at most a million, and print the average time. |
| `--frames N` | Open a real window, show N frames and quit. Use this option on its own. |
| `--action N` | Open the program as usual, then send `VV_INVOKE` with action N. On Windows, a copy of the program that is already open takes the action instead. |
| `--help` | Print the options. Use this one on its own. |

`--press` and `--focus` look for the `.key` of a node first, and then for its label. Many components have no key, so `--press Save` finds the button with that label. If two controls match, the first one wins, so give them [keys](components.md#give-keys).

Keys have the names of [shortcuts](input.md#bind-shortcuts): `tab`, `enter`, `space`, `escape`, `backspace`, `delete`, `left`, `right`, `up`, `down`, `home`, `end`, `pageup`, `pagedown`, `insert`, `menu`, `f1` to `f24`, and every letter, digit and sign. In a script, `cmd` is Command on macOS and Control elsewhere.

| Exit status | Meaning |
| --- | --- |
| 0 | Everything worked. |
| 1 | A file couldn't be written, or the view was larger than its [limits](performance.md#know-the-limits). |
| 2 | An option was wrong, or a control wasn't there. |

## Know what is different

- `VV_READY` doesn't arrive, because no window opens. What your app does there, a script doesn't see.
- Web pages, screen recording, file pickers, menus and other parts of the desktop aren't available. Their functions return false or `NULL`.
- The clipboard and the keychain are in memory. A script neither reads nor changes yours.
- Pictures and other assets load in real time. Vivid waits up to ten seconds for them before the next option.
- Time comes from the frames and not from the clock, so animations look the same in every run.

## Inspect a control

```sh
./build/release/KitchenSink --press motion --tree - \
  | jq '.. | objects | select(.key? == "motion") | .checked'
```

The expected output is `false`.

| Field | Contents |
| --- | --- |
| `role`, `label`, `key` | What the node is, its name, and its `.key`. |
| `bounds` | Its place in points: left, top, width and height. |
| `visible` | False if a parent clips it away. |
| `disabled`, `focused`, `checked`, `value` | The state of a control. The value of a hidden password is empty. |

Text widths and pictures vary a little between systems, fonts and scales. Compare pictures only on the same system.

## Measure frame construction

```sh
./build/release/KitchenSink --bench 50000
./build/release/KitchenSink --press stress --bench 20000
```

The result has the average time to build a frame, and the counts of nodes, instances and glyphs. It leaves out the GPU and the time to show the frame. [Performance](performance.md#measure-a-view) explains the other tools.
