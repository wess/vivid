# Headless tools

Use the same application executable to script interaction, inspect its semantic tree, or save a PNG. These commands run without a display server or GPU. Keep a working system font setup so the library can rasterize text.

## Run a script

```sh
./build/release/KitchenSink --size 570x650 --scale 2 \
  --press run --focus name --key end --text ' noir' \
  --tree build/tree.json --png build/scene.png
```

The program applies input flags in the order you pass them and builds a view between events. Set the size and scale before your first click or keyboard action. Pass `--tree -` for JSON on stdout. Keep benchmark output separate from that stream by reading stderr.

## Command reference

| Flag | Action |
| --- | --- |
| `--size WIDTHxHEIGHT` | Set the logical viewport size. |
| `--scale N` | Set the pixel scale from 1 through 4. |
| `--press KEY` | Activate the visible node with that stable string key. |
| `--focus KEY` | Focus a visible node by its key. |
| `--text UTF8` | Send text to the focused text box. |
| `--key NAME` | Send a keyboard event. Names include `tab`, `enter`, `space`, `escape`, `backspace`, `delete`, direction keys, `home`, and `end`. |
| `--pointer X,Y` | Click at logical coordinates. |
| `--wheel X,Y,DELTA` | Scroll at logical coordinates. A positive delta advances the scroll offset. |
| `--tree FILE` | Write JSON roles, labels, keys, bounds, and exposed control state. |
| `--png FILE` | Save an RGBA PNG. Each dimension can be at most 4,096 physical pixels. |
| `--bench N` | Time repeated headless frame builds. |
| `--frames N` | Open a native window, submit N frames, and exit. Use this flag on its own. |
| `--help` | Print the available options. |

The native app opens when you run it without flags. For scripted tests, use keys for semantic actions and coordinates for layout or hit-testing checks.

## Inspect a control

```sh
./build/release/KitchenSink --press motion --tree - \
  | jq '.. | objects | select(.key? == "motion") | .checked'
```

The expected output is `false`. Useful JSON fields include `focused` for actionable controls, `checked` for toggles, `value` for sliders and text boxes, and `visible` for elements inside their clip. Font advances and raster output can vary by operating system, font, and pixel scale.

## Measure frame construction

```sh
./build/release/KitchenSink --bench 50000
./build/release/KitchenSink --press stress --bench 20000
```

The benchmark reports wall time per CPU frame build from a warmed view plus its node, instance, and glyph counts. It excludes PNG rendering and native GPU presentation. Use a native profiler for CPU idle, GPU work, and process memory.
