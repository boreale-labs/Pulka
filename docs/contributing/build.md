# Build from source

Part of the [contributor's guide](../../CONTRIBUTING.md).

| Command | What it does | Needs |
|---|---|---|
| `make test` | Host unit tests of the kit's console-free C and of the UI-free C++ helpers and flow logic, with ASan + UBSan (`SAN=` to turn them off) and libstdc++'s assertions; the suites run in parallel, all of them even when one fails | gcc and g++ with the sanitizers, zlib, zstd and lz4 headers, the Aurore submodule — no devkitPro |
| `make desktop` | The real UI on Linux, against a simulated console and the demo's made-up games ([the simulator](simulator.md)), with Aurore's debugging aids read from the environment (`AURORE_INSPECTOR=1`, `AURORE_HOT_RELOAD=<resources folder>`) | GLFW / X11 / Wayland / D-Bus dev packages, libzstd, and Playwright for Python with Pillow for the demo's pictures (`DESKTOP_DEMO=`: without the demo) |
| `make agent` | `build-agent/`, the shared agent (the sysmodule that holds the console's one broker connection) and the `version.txt` that says which one it is; `make` prepares it first and the app carries it in its romfs (`sysmodules/agent/`, `cmake/bundle_sysmodules.cmake`). It follows `library/boreale-link` (`tools/carry_agent.py`): the published file when the submodule is on a `vX.Y.Z` tag, compiled from the commit otherwise, and then shown as `main` and that commit | as `make` |
| `make` | `./pulka.nro` — drawn with deko3d (`GL=1` for OpenGL), with the agent in its romfs | devkitPro `switch-dev`, `DEVKITPRO` set |
| `make switch2` | `./pulka-switch2.nro`, the same code built for the Switch 2 with [ounce-devkit](https://github.com/ouncebrew/ounce-devkit)'s libounce and drawn with drako3d (Aurore's `docs/platforms.md`). It **compiles only**: the build has never run on a console, carries the agent as a kaiHEN plugin (`tools/carry_agent.py --switch2`, `sysmodules/agent-switch2/`), has no installer (the kit's `sys_capable` hides the installer and the compression there), and only places a NUP package in the deposit folder. CI builds it from Aurore's `switch2/scripts` image, without being required | ounce-devkit, drako3d, uam2, `aarch64-none-elf-cmake` after `. $DEVKITPRO/switch2vars.sh` |
| `make dist` | `./pulka.zip` (SD-card layout, reproducible) | as above |
| `make check` | `make test`, then the resource, source and compatibility checks ([tests](tests.md)) | as `make test`, Python 3 |
| `make fuzz` | libFuzzer runs of the parsers of outside data ([tests](tests.md)) | clang with libFuzzer |
| `make web`, `make web-serve` | [The web simulator](../../web/README.md) in `build-web/simulator/`, then served at <http://localhost:8000> | Emscripten (`emcmake`), libzstd and zlib; Playwright for Python with Chromium, and Pillow, for the demo's pictures |
| `make site` | [The website](../../site/README.md) in `build-site/`, its links checked, with the simulator once `make web` built it, served at <http://localhost:8000> | Python 3 and Python-Markdown |
| `make nxlink` | `make`, then sends `pulka.nro` to a console's homebrew menu over the network | as `make`, `nxlink` |
| `make clean` | Deletes the Switch and desktop builds and what `make dist` made | |
| `./run.sh [ip]` | Builds in the `devkitpro/devkita64` Docker image, at the digest CI uses (read from `build.yml`), optionally `nxlink`s to a console | Docker |

Clone with submodules (`git clone --recursive`, or `git submodule update --init --recursive`; Aurore has submodules of its own, SDL and nanovg among them, and nanovg has stb in one: `--recursive` takes them all): Aurore is pinned at `library/aurore/`: [Aurore](https://github.com/boreale-labs/Aurore) (`main`), our fork of xfangfang/borealis, with the fixes PlayGuard and Pulka need in it (one commit each, its message says why; those that were patches name theirs, `patch 0007`) and a few taken from borealis' other forks. A change to it is a pull request there, then a submodule bump here.

On Debian or Ubuntu, the desktop build needs `cmake libgl1-mesa-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxkbcommon-dev libwayland-dev wayland-protocols libdbus-1-dev libcurl4-openssl-dev zlib1g-dev libzstd-dev libwebp-dev`, and `libmbedtls-dev` to share files over HTTPS as the console does (plain HTTP without it; the host tests need it too); its smoke test `xvfb xdotool imagemagick dbus`.

LZ4 (BSD 2-Clause, version 1.11.1) is kept in `third_party/lz4/` with its licence and built into the app on every platform (`pulka_lz4` in `CMakeLists.txt`): the developer tool that compresses an installed game (Help & tools › Developer) uses it, and nothing has to be installed for it. To update it, replace the four sources and `LICENSE` by those of a release's `lib/` folder. One local patch is kept in `lz4hc.c` (the line marked `Pulka:`, `BYTE*` to `char*` in `LZ4HC_compress_optimal`'s caller, to silence a CodeQL false positive with the same byte offset): put it back after the replacement, or drop it once upstream no longer triggers the alert.
