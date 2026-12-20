# iOS build

## Quick start (macOS)

From the repository root, after a PC build has produced `build-gen-tables/` (tables contain
addresses only; no ROM is needed on the Mac):

```bash
bash tools/ios/setup_deps.sh
tools/ios/build_all.sh build-gen-tables [art-folder] [icon]
```

`setup_deps.sh` requires full Xcode (for `xcodebuild` and the `iphoneos` SDK), verifies the
macOS tools, installs CMake 3.21-3.x and Ninja into `build-ios-deps/venv` when they are
missing (falling back to Homebrew), fetches the shared GBA dependency into
`build-gba-work/`, and writes `build-ios-deps/env.sh` with `PATH`, `GBAW_WORK` and
`SSR_GBA_DIR`. The build script loads it automatically; caller environment variables take
precedence. CMake fetches pinned SDL2 (plus its iOS scene-lifecycle patch) and libpng source
at configure time. No third-party program is stored in the repository.

## Options

```bash
bash tools/ios/setup_deps.sh --deps-dir /path/to/deps
bash tools/ios/setup_deps.sh --no-packages   # tools already installed; skip venv/Homebrew
bash tools/ios/setup_deps.sh --no-gba        # DS-only setup; skip the GBA dependency
```

For a custom deps folder, set `FULLDEX_IOS_ENV=/path/to/deps/env.sh` when building.
`SSR_IOS_TARGET=simulator` builds for the iOS Simulator (with `SSR_IOS_ARCH`); the default
is an unsigned device `.ipa` for sideloading. `SSR_GBA_DIR=` empty builds DS-only.

## Requirements

- macOS with full Xcode selected (`xcode-select`), the iOS device SDK, and Xcode
  command-line tools (`git`, `python3`, `codesign`, `xcrun`, `lipo`, `strip`, `ditto`, `zip`,
  `plutil`)
- CMake 3.21-3.x and Ninja (the setup script provides a local venv or Homebrew fallback)
- Shared GBA dependency (prepared by `setup_deps.sh`; CI's `tools/apple/fetch_gba.sh`
  produces `gba.env` beside packed release inputs)

Output: `build-ios-dist/pokemon-ds-wide-ios.ipa` (or
`build-ios-dist/Pokemon Fulldex.app` for the Simulator). Full developer notes are in
[`docs/DEVELOPING.md`](../../docs/DEVELOPING.md#apple-builds).
