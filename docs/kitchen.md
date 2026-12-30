# Tour KitchenSink

KitchenSink exercises the desktop backend, controls, layout, and headless tools in one C application. Build it from the Vivid source checkout with Goose 0.3.0 or later.

## Run the example

```sh
goose kitchen
./examples/kitchensink/build/release/KitchenSink
```

![KitchenSink on Metal with motion, density, text, palette and preview controls](../assets/kitchensink.png)

| Control | Try it |
| --- | --- |
| Run scene | Change the waveform and increment the run counter. |
| Spring motion | Toggle interpolation for the density and preview. |
| Particle density | Drag the slider or use the arrow keys while it has focus. |
| Scene name | Insert text, move the caret, and use Backspace or Delete. |
| Palette | Cycle Juniper, Dusk, and Ember. |
| Stress test | Draw 1,000 additional particles in the preview. |

Resize the window to stack the control panels, or scroll inside the gallery to reach the keyboard guide. The native loop stops requesting frames when the view is idle.

## Read the source

You can unpack the [Vivid source archive](../downloads/vivid.tar.gz) and read these files under `examples/kitchensink/src`.

| File | Purpose |
| --- | --- |
| `main.c` | App configuration and fixed frame capacities |
| `model.c` | State transitions for input and editing |
| `view.vv` | Header, layout, navigation, and scrolling in a `.vv` view |
| `hero.c` | Gradient panel, image generation, and scene controls with C blocks |
| `controls.c` | Toggle, slider, text field, and palette with direct node calls |
| `details.c` | Waveform, particle overlay, and status |

The three view files use the three ways to [write a view](views.md). `goose.yaml` declares the plugin that `view.vv` needs.

## Capture the example

```sh
cd examples/kitchensink
./build/release/KitchenSink --size 570x650 --scale 2 \
  --press run --press motion --focus name --key end --text ' noir' \
  --png build/kitchensink.png --tree build/kitchensink.json
```

To open a native window and submit a fixed number of frames, pass `--frames 240`. To time CPU view construction while the stress scene is active, use `--press stress --bench 20000`. The CPU benchmark excludes GPU presentation.
