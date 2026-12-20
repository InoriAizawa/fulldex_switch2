# Mac build

## Quick start (macOS)

From the repository root, after a PC build has produced `build-gen-tables/` (tables contain
addresses only; no ROM is needed on the Mac):

```bash
bash tools/mac/setup_deps.sh
tools/mac/build_all.sh build-gen-tables [art-folder] [icon]
```

`setup_deps.sh` verifies Xcode command-line tools and the macOS SDK, installs CMake
3.21-3.x and Ninja into `build-mac-deps/venv` when they are missing (falling back to
Homebrew), fetches the shared GBA dependency into `build-gba-work/`, and writes
`build-mac-deps/env.sh` with `PATH`, `GBAW_WORK` and `SSR_GBA_DIR`. The build script loads it
automatically; caller environment variables take precedence. CMake fetches pinned SDL2 and
libpng source at configure time. No third-party program is stored in the repository.

## Options

```bash
bash tools/mac/setup_deps.sh --deps-dir /path/to/deps
bash tools/mac/setup_deps.sh --no-packages   # tools already installed; skip venv/Homebrew
bash tools/mac/setup_deps.sh --no-gba        # DS-only setup; skip the GBA dependency
```

For a custom deps folder, set `FULLDEX_MAC_ENV=/path/to/deps/env.sh` when building.
`SSR_MAC_ARCH=arm64|x86_64` selects the target architecture, and `SSR_GBA_DIR=` empty builds
DS-only.

## Requirements

- macOS with Xcode command-line tools (`xcode-select --install`) and the macOS SDK
- Git, Python 3, CMake 3.21-3.x, Ninja (the setup script provides a local venv or Homebrew
  fallback), plus `codesign`, `xcrun`, `lipo`, `strip`, `ditto`, `zip` and `plutil`
- Shared GBA dependency (prepared by `setup_deps.sh`; CI's `tools/apple/fetch_gba.sh`
  produces `gba.env` beside packed release inputs)

Output: `build-mac-dist/pokemon-ds-wide-pc-macos-<arm64|x86_64>.zip`. Full developer notes
are in [`docs/DEVELOPING.md`](../../docs/DEVELOPING.md#apple-builds).
