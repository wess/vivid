# Platform setup

Vivid needs a C11 compiler and the development files of your system. `tools/platform` prints the flags for the compiler and the linker, and your app's manifest calls it. This page lists what to install and what differs between systems.

## macOS

Install Xcode or the Command Line Tools. There is nothing else to add.

```sh
goose build --release
goose kitchen
./examples/kitchensink/build/release/KitchenSink --frames 120
```

Vivid opens windows with AppKit, draws with Metal, and shapes text with Core Text.

## Windows

You need Windows 10 or 11 and a Clang or GCC that targets Windows, such as the CLANG64 environment of [MSYS2](https://www.msys2.org). Goose doesn't run on Windows. In the MSYS2 shell, build the library with a script instead, and compile your app against it:

```sh
pacman -S mingw-w64-clang-x86_64-clang findutils
VIVID_CC=clang sh tools/build
clang -std=c11 -Iinclude $(sh tools/platform cflags) site/tutorial/main.c \
  build/release/libvivid.a $(sh tools/platform libs) -o counter.exe
```

To cross-compile with Goose from another system, set `VIVID_SYSTEM=Windows`, point `VIVID_CC` at a compiler for Windows, and put its `ar` and `ranlib` on your path. The `.vv` translator runs on your own system, so it uses `cc` or `VIVID_HOSTCC`. Keep the builds for x64 and Arm64 apart.

Vivid uses Win32 for windows, Direct3D 12 for drawing, and DirectWrite for text. Without a suitable GPU it uses the software renderer of Windows.

The tests pass on Windows 11 as Arm64 and x64 programs, and the example apps run there in a virtual machine without a graphics card. Test your app on a computer with one before you release it.

The title bar of the system follows the light or dark mode of Windows, not the theme of your app. For an app that is always dark, [draw your own title bar](window.md#draw-your-own-title-bar).

Windows takes a program with `update` in its file name for an installer and asks for administrator rights. Pick another name, or add a manifest with the execution level `asInvoker`.

## Linux

Install a C compiler, a Vulkan driver, a font, and the development files of Fontconfig, FreeType, HarfBuzz, FriBidi, Vulkan and X11. On Debian or Ubuntu:

```sh
sudo apt install build-essential pkg-config libfontconfig-dev libfreetype-dev \
  libharfbuzz-dev libfribidi-dev libvulkan-dev libx11-dev mesa-vulkan-drivers fonts-dejavu
```

For Wayland, add these. `wayland-protocols` must be 1.21 or later:

```sh
sudo apt install libwayland-dev wayland-protocols libxkbcommon-dev
```

If they are there, the build includes both. The app then prefers Wayland and falls back to X11 when `DISPLAY` is set. Set `VIVID_WAYLAND=0` during the build to leave Wayland out.

Vivid loads these at run time, and works without them:

| Package | Used for |
| --- | --- |
| `libgdk-pixbuf-2.0-0` | Pictures |
| `libsecret-1-0` | Secrets |
| `libdbus-1-3` and xdg-desktop-portal | File dialogs, dark mode and reduced motion |
| `libxcursor1`, `libxrandr2` | Cursors and screens on X11 |

Install fonts for the scripts and the emoji that your app shows, such as `fonts-noto-core`, `fonts-noto-cjk` and `fonts-noto-color-emoji`.

## Know what each system has

Where a system lacks something, the function returns false or `NULL`, and the rest of your app works on.

| Feature | macOS | Windows | Linux |
| --- | --- | --- | --- |
| `vivid_menus` | Yes | No. Use `MenuBar`. | No. Use `MenuBar`. |
| `vivid_dock`, `vivid_edited`, `vivid_window_tabs` | Yes | No | No |
| `vivid_dock_menu` | Dock icon | Taskbar button, without submenus | No |
| `vivid_menu_check` | Yes | In the tray menu | No |
| `vivid_url_scheme` | macOS 12 and later | No | No |
| `vivid_window_decorate`, `_inset`, `_menu`, `_app_id` | No | No | Yes |
| `vivid_window_backdrop` | Yes | Only if it opened transparent or blurred | The same on X11. Blur needs KWin or a compositor like it. |
| `vivid_windows` | Yes | Yes | On X11. Wayland doesn't tell the order. |
| `vivid_tray`, `vivid_recent` | Yes | Yes | No |
| `vivid_pick` | Yes | Yes | With a desktop portal |
| `vivid_prompt` | Yes | Yes | Drawn by Vivid |
| `vivid_secret` | Keychain | Credential Manager | With libsecret and a secret service |
| `vivid_web` | WebKit | With the WebView2 runtime | No |
| `vivid_capture` | Yes | Yes | On X11, not on Wayland |
| Updates in place | Installed `.app` | No. Opens the page. | AppImage |
| Screen readers | No | No | No |

The components have roles and labels, which you can see with `--tree`. No host passes them to the system's screen reader yet.

## Validate a build

```sh
goose check
goose kitchen
./examples/kitchensink/build/release/KitchenSink --frames 30
```

The first command runs the tests without a window. The last one opens a window, shows 30 frames and quits, which tests the driver too. `.github/workflows/check.yml` does this on every push, with a virtual display and a software driver on Linux. It is a working example of a setup for all three systems. See [Work on Vivid](develop.md#run-the-checks) for the other checks.
