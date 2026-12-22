# Platform setup

Use a C11 compiler and the development libraries for your target. Vivid's platform script emits native SDK and linker flags for each application build.

## macOS

Use Xcode or the Command Line Tools. With Goose on your path, the root project builds the Vivid library and the KitchenSink example as follows.

```sh
goose build --release
goose kitchen
./examples/kitchensink/build/release/KitchenSink --frames 120
```

Vivid opens the window with AppKit, renders with Metal, and uses Core Text and Core Graphics to rasterize glyphs. The compiler needs the macOS SDK. The example can also run headlessly from a noninteractive shell.

## Windows

Use Windows 10 or 11 with Direct3D 12. Use a POSIX shell for Goose and a target toolchain that exposes Win32 and the Direct3D 12 SDK imports. In an MSYS-style setup, use a Windows-targeting compiler rather than the compiler targeting the POSIX shell runtime. The archiver and indexer must support COFF.

If you're cross-compiling, set `VIVID_SYSTEM=Windows` and point `VIVID_CC` at your Windows compiler wrapper. Put COFF-capable `ar` and `ranlib` on your path. Use separate checkouts or build directories for Arm64 and x64. See [Install with Goose](install.md) for the forwarded flags in the app manifest.

Run the result on Windows. If your toolchain emits the executable without an extension, copy it as `KitchenSink.exe` before launching it there.

```powershell
.\KitchenSink.exe --frames 120
```

Vivid uses Win32 for the window, Direct3D 12 and DXGI for drawing and presentation, and GDI for text. It can choose the Windows software adapter when the default device is unavailable.

## Linux

Install the Vulkan loader and driver for your GPU, a C compiler, Fontconfig, FreeType, X11 development headers, and at least one installed font. For Debian or Ubuntu:

```sh
sudo apt install build-essential pkg-config libvulkan-dev libx11-dev libfontconfig1-dev libfreetype-dev fonts-dejavu-core
```

Add these packages to build the optional native Wayland host:

```sh
sudo apt install libwayland-dev wayland-protocols libxkbcommon-dev
```

When the Wayland tooling and libraries are available, Vivid generates the shell protocol bindings at build time. It prefers Wayland in a Wayland session and can open an X11 window otherwise. Set `VIVID_WAYLAND=0` while building to compile the X11 host alone.

```sh
goose kitchen
./examples/kitchensink/build/release/KitchenSink --frames 120
```

A software Vulkan driver such as Mesa's Lavapipe can exercise presentation in a test environment. Driver timings in a software renderer or VM do not describe hardware throughput.

## Validate a build

```sh
goose check
./examples/kitchensink/build/release/KitchenSink --tree build/kitchensink.json
```

The first command exercises library behavior. The second builds an application tree without a window. Use a separate native `--frames` run to check window creation and presentation.
