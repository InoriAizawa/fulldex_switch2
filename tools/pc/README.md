# PC build

## Quick start (Linux or WSL2)

From the repository root:

```bash
tools/pc/setup_deps.sh
tools/pc/build_all.sh both "<your SoulSilver US.nds>"
```

`tools/pc/setup_deps.sh` installs the host packages on Debian/Ubuntu, fetches the shared
GBA dependency (pinned mGBA and widescreen patches) into `build-gba-work/`, and writes
`build-pc-deps/env.sh` with `GBAW_WORK` and `SSR_GBA_DIR=gba`. `tools/pc/build_all.sh`
loads that file automatically; existing environment variables take precedence. SDL2
(Windows MinGW package and Linux source), `appimagetool` and the ARM64 runtime are fetched
by the build into `build-pc-deps/` with pinned checksums where supplied. No third-party
program is stored in the repository.

## Options

```bash
tools/pc/setup_deps.sh --target all|both|linux|windows|linux-arm64
tools/pc/setup_deps.sh --deps-dir /path/to/deps
tools/pc/setup_deps.sh --no-packages   # host packages already installed
tools/pc/setup_deps.sh --no-gba        # DS-only setup; skip the GBA dependency
```

`all` (the default) prepares Linux x86_64, Windows x86_64 and Linux ARM64; `both` prepares
what `tools/pc/build_all.sh both` builds (Linux x86_64 and Windows). For a custom deps
folder, set `FULLDEX_PC_ENV=/path/to/deps/env.sh` (or `FULLDEX_PC_DEPS=/path/to/deps`) when
running the build.

Build targets:

```bash
tools/pc/build_all.sh windows      "<your SoulSilver US.nds>"
tools/pc/build_all.sh linux        "<your SoulSilver US.nds>"
tools/pc/build_all.sh linux-arm64  "<your SoulSilver US.nds>"
tools/pc/build_all.sh both         "<your SoulSilver US.nds>"
```

## Requirements

- Linux or WSL2 (Ubuntu 24.04) with Git, CMake, Ninja, Python 3 with Pillow, curl, tar,
  zip, pkg-config and binutils (`readelf`, `strip`)
- Linux x86_64/ARM64: SDL2 development files, libpng/zlib, X11/Wayland/xkbcommon/libdecor,
  EGL/GLES, DRM/GBM, ALSA/PulseAudio/libudev headers and `zsync`
- Windows cross-build: `g++-mingw-w64-x86-64-posix`; optional 3DS add-on needs
  `glslang-tools` and `libvulkan-dev`
- Linux ARM64: `g++-aarch64-linux-gnu`, `patchelf`, `libwayland-bin`
- GBA: prepared by `tools/gba/setup_deps.sh` (called by `setup_deps.sh`)

`SSR_GBA_DIR` can be set empty to build DS-only. `GBAW_WORK`, `GBAW_MGBA` and
`GBAW_PATCHES` override the GBA work folder/paths. Outputs land in `build-pc-dist/`; the
PC build also writes `build-gen-tables/`, which the Mac and iOS builds consume. Full
developer notes and release options are in
[`docs/DEVELOPING.md`](../../docs/DEVELOPING.md#ds--pc-build).
