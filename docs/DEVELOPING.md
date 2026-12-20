# Developing Pokémon Fulldex

This is the developer guide for building, testing and packaging Fulldex. For the player-facing
guide see [`README.md`](../README.md); the rules every change follows are at the end, in
[Rules for every change](#rules-for-every-change). Player install guides live in [`howto/`](howto/).

## Layout

| Path | What it is |
| --- | --- |
| `frontend/` | C++17/SDL2 front end and the all-games launcher (`pc_launcher.cpp`) |
| `frontend/ui_translations.h`, `frontend/guide_translations.h` | Generated interface text; never edit by hand |
| `melonDS/` | DS emulator core |
| `gba/` | GBA player: mGBA + widescreen renderer + its frontend |
| `runtime/` | Recompilation runtime used by the single-game path |
| `gen/` | Generated single-game tables and recompiled code (git-ignored) |
| `layouts/` | ROM layouts used by `tools/recomp.py` |
| `localisation/` | Translation catalogues (`*.json`) and their README |
| `tools/pc/` | PC/Steam Deck build and packaging |
| `tools/android/` | Android build and packaging |
| `tools/apple/`, `tools/mac/`, `tools/ios/` | Apple helpers, Mac app, iOS build |
| `tools/switch/` | Shared Switch build helpers and release packaging |
| `tools/switch1/`, `tools/switch2/` | Switch 1 and Switch 2 all-games build entry points |
| `third_party/fulldex-3ds/` | FullDex 3DS translator adapter (EUPL-1.2, from Toronja Loader v0.2.1) |
| `third_party/fulldex-3ds-player/` | Patch for the FullDex 3DS playback player built from Toronja Loader v0.2.1 |
| `tools/soulsilver/`, `tools/bw1/`, `tools/bw2/`, `tools/platinum/`, `tools/regions/` | Per-game tables and addresses |
| `tools/localisation/` | Translation and font generators |
| `tools/updater/` | Release checksums and binary build IDs |
| `tests/` | Python/C++/Android tests and the ROM-free smoke fixture |
| `docs/` | This guide, feature notes, screenshots and player how-tos |
| `build-*/` | Build output (ignored) |

## Prerequisites

Common: Linux or WSL2 (Ubuntu 24.04), Git, CMake, Ninja, Python 3, curl, SDL2 development
headers, libpng, zlib.

Every platform has a setup script that installs or verifies its prerequisites, pulls pinned
dependencies into git-ignored `build-*` folders (never into the repository), and writes an
`env.sh` where paths are needed. The build entry points load these automatically:

- PC: `tools/pc/setup_deps.sh`
- Android: `tools/android/setup_deps.sh`
- Mac and iOS (on macOS): `tools/mac/setup_deps.sh`, `tools/ios/setup_deps.sh`
- Switch 1 and Switch 2: `tools/switch1/setup_deps.sh`, `tools/switch2/setup_deps.sh`
- GBA dependency (shared): `tools/gba/setup_deps.sh`

Each setup script accepts `--no-packages` to skip system/devkitPro package installation when
those are already present, and the platform scripts support `--no-gba` where GBA is optional.
They require network access for downloads. No third-party program or binary is vendored in the
repository.

- Windows target: MinGW-w64 (`g++-mingw-w64-x86-64-posix`); with `SSR_3DS_WIN_DIR`, Ultra Sun and
  Ultra Moon's add-on also needs `glslang-tools` and `libvulkan-dev` (left out with a note without them)
- Linux AppImage: `zsync`, Python Pillow (`python3-pil`); `appimagetool` is fetched by the script
- Linux ARM64: `g++-aarch64-linux-gnu`, `patchelf`
- Android: Android SDK with `build-tools;34.0.0`, `platforms;android-34`,
  `ndk;27.2.12479018`, JDK 17, `python3-pil`; `tools/android/setup_deps.sh` installs the SDK
  command-line tools and packages under `~/android-sdk` (or `$ANDROID_SDK`) for you
- GBA: mGBA at the pinned commit plus the widescreen patches, prepared by
  `tools/gba/setup_deps.sh` (or automatically by the platform setup scripts and Switch builds)
- Switch 1: devkitPro with `switch-dev`, `switch-sdl2`, `switch-curl`, `switch-zlib`,
  `switch-mesa`, `switch-glad`, `switch-ffmpeg` (required for the 3DS player's AAC decoder)
  and the EGL/Mesa portlibs (Docker fallback exists for single-game builds, not the all-games
  build)
- Switch 2: the ouncebrew Switch 2 devkit installed into devkitPro (`libounce`, `kaiHEN`,
  Switch 2 portlibs/OunceVK), plus a separately built Switch 2 **drako3d** library/headers and
  **uam2** shader compiler; see [Switch 2 build](#switch-2-build)

On immutable systems (SteamOS, Bazzite, Silverblue) build inside a Ubuntu 24.04 container or
distrobox rather than modifying the host.

### Building in a container

The release builds are made this way, and it also works on any host without the build
packages. From the repository root:

```bash
podman run --rm --security-opt label=disable \
  -v "$PWD:/src" \
  -v "$HOME/.local/share/pokemon-ds-wide/roms:/roms:ro" \
  -w /src ubuntu:24.04 bash -c '
set -e
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq cmake ninja-build g++ pkg-config git curl python3 python3-pil file zip \
  g++-mingw-w64-x86-64-posix glslang-tools libvulkan-dev libsdl2-dev libpng-dev zlib1g-dev zsync \
  libx11-dev libxext-dev libxcursor-dev libxi-dev libxfixes-dev libxrandr-dev libxrender-dev libxss-dev \
  libwayland-dev libxkbcommon-dev libdecor-0-dev libegl1-mesa-dev libgles2-mesa-dev libdrm-dev libgbm-dev \
  libasound2-dev libpulse-dev libudev-dev >/dev/null
tools/pc/build_all.sh both "/roms/<your-soulsilver-us.nds>"
'
```

Notes:

- Rootless Podman maps the container's root to your user, so `build-pc-*` output stays owned
  by you even though `HOME` inside the container is `/root`.
- `--security-opt label=disable` is needed on SELinux hosts (Fedora) for the bind mounts.
- Only run one `build_all.sh` at a time: concurrent runs share `build-decomp-*` Git
  checkouts and fail on `index.lock`.
- If the repository is on a root-owned or otherwise mismatched mount, add
  `git config --global --add safe.directory '*'` inside the container.

## Recompiled native executable (single game)

The root `setup.sh` is the original ssrecomp path: it fetches the pokeheartgold decompilation,
builds the game from your own ROM, generates the recompiled C++ and compiles a native
executable for that one ROM. It is **not** the all-games launcher, and its output contains
game code: keep it local.

```bash
./setup.sh                 # asks before installing packages
./setup.sh --deps          # install packages without asking (sudo)
./setup.sh --decomp DIR    # use an existing pokeheartgold checkout
./setup.sh --rom FILE      # also check a ROM against the build
./setup.sh --jobs N
./setup.sh --desktop       # add a menu entry
```

The multi-game builds below are a different path: they read the SoulSilver ROM only for table
addresses and ship no game code. `tools/recomp.py`, `runtime/recomp_*` and `layouts/` are the
generator, runtime and ROM layouts behind the single-game path.

## DS / PC build

Prepare the host packages and the shared GBA dependency on Debian/Ubuntu (or run with
`--no-packages` if the packages are already installed):

```bash
tools/pc/setup_deps.sh
```

The setup script accepts `--target all|both|linux|windows|linux-arm64` (default `all`; `both`
matches `build_all.sh`'s Linux x86_64 + Windows pair), `--deps-dir DIR`, `--no-packages` and
`--no-gba`. It fetches mGBA and the widescreen patches into `build-gba-work/` and writes
`build-pc-deps/env.sh` with `GBAW_WORK` and `SSR_GBA_DIR=gba`; `tools/pc/build_all.sh` loads it
automatically (override with `FULLDEX_PC_ENV`, or relocate the dependency folder with
`FULLDEX_PC_DEPS`). SDL2 and AppImage tooling are fetched by the build into
`build-pc-deps/` with pinned checksums.

```bash
tools/pc/build_all.sh linux        "<your SoulSilver US.nds>"
tools/pc/build_all.sh windows      "<your SoulSilver US.nds>"
tools/pc/build_all.sh linux-arm64  "<your SoulSilver US.nds>"
tools/pc/build_all.sh both         "<your SoulSilver US.nds>"
```

The ROM must be SoulSilver US (header game code `IPGE`). It is read only for table addresses;
the downloads contain no game data. Outputs land in `build-pc-dist/`:

- `pokemon-ds-wide-pc-windows-x86_64.zip`
- `pokemon-ds-wide-pc-linux-x86_64.tar.gz`
- `pokemon-ds-wide-pc-linux-x86_64.AppImage` (+ `.zsync`)
- `pokemon-ds-wide-pc-linux-aarch64.*`

The script also writes `build-gen-tables/` (SoulSilver and HeartGold's tables and the portable
function profiles) and `build-pc-data/funcs/` (one function table per game). The Mac and iOS
builds consume `build-gen-tables/`, so build the PC target first on a machine that has the ROM.

Optional environment variables:

- `SSR_PC_ART=<folder>`: game-list box art, `<code>.jpg` (IREO, IRBO, IPGE …)
- `SSR_PC_ICON=<file.ico>`: Windows icon
- `SSR_LINUX_ICON=<file>`: AppImage icon
- `SSR_GBA_DIR=<path>`: include the GBA games (set to `gba` by `tools/pc/setup_deps.sh`; set it
  empty to build DS-only)
- `GBAW_WORK=<path>`: the GBA work folder (default `$HOME/pokemon-gba-wide` for a manual build,
  or `build-gba-work` when written by `tools/pc/setup_deps.sh`)
- `GBAW_MGBA=<path>` / `GBAW_PATCHES=<path>`: override the mGBA checkout and patches separately
- `SSR_POKEMON_HUB=ON`: the Hub's cloud saves and Pokémon moving
- `FULLDEX_RELAY_URL=<url>`: the theme Gallery relay
- `FULLDEX_GOOGLE_CLIENT_FILE=<file>`: the Google sign-in client, two lines; **never commit it**
- `SSR_3DS_LINUX_KIT=<folder>` (x86_64) and `SSR_3DS_WIN_DIR=<folder>` (Windows): the Omega
  Ruby / Alpha Sapphire program placed in `3ds/program/`; the games' dumps are not part of it.
  On Windows, Ultra Sun and Ultra Moon's add-on (`tools/pc/usum-addon`, single-screen battle
  buttons and X menu) is built and put in front of the program's `SDL2.dll`, which becomes
  `SDL2_real.dll`

### GBA games

The GBA player source is `gba/` (mGBA with `patches/mgba-wide.patch`, the player frontend, and
`wide-patches/`). `gba/README.md` states:

> The release builds point `SSR_GBA_DIR` at this folder.
> Not included: the games' box art (`art/*.jpg`, Nintendo's artwork).

Prepare the work folder with the shared helper (no third-party source is committed):

```bash
bash tools/gba/setup_deps.sh [--work DIR]
```

The default work folder is `$GBAW_WORK`, or `build-gba-work/` in the repository. The helper
fetches the committed mGBA revision, applies `gba/patches/mgba-wide.patch`, and copies
`gba/wide-patches/` into `DIR/build/patches/`. It is idempotent and refuses to overwrite a
non-mGBA checkout or a checkout at another revision. The platform `setup_deps.sh` scripts call
it automatically and write `GBAW_WORK`/`SSR_GBA_DIR` into their `env.sh`.

Then build with `SSR_GBA_DIR="$PWD/gba"` (or rely on the setup script's env). The CMake
checks:

- `$GBAW_WORK/mgba/include/mgba/internal/gba/video.h`
- `$GBAW_WORK/build/patches/<game>-wide.ips`

Override with `GBAW_WORK`, `GBAW_MGBA`, `GBAW_PATCHES`.

### Container gotcha

For a manual build CMake defaults to `$ENV{HOME}/pokemon-gba-wide`; the setup scripts write a
repo-local `build-gba-work` path into `env.sh` and the build scripts pass it to CMake. If you
mount the work folder elsewhere (e.g. `/gba-work`), create it at the expected path inside the
container, or pass `GBAW_WORK`, `GBAW_MGBA` and `GBAW_PATCHES`. An empty `SSR_GBA_DIR` produces
a DS-only build (or APK).

## Full release build (PC)

This is the recipe used for the downloadable PC release. It builds Linux (tar.gz and
AppImage) and Windows, with the GBA games, the online features and the 3DS program:

```bash
podman run --rm --security-opt label=disable \
  -v "$PWD:/src" \
  -v "$HOME/.local/share/pokemon-ds-wide/roms:/roms:ro" \
  -v "$HOME/.config/pokemon-ds-wide/fulldex-google-client.txt:/src/fulldex-google-client.txt:ro" \
  -v "$HOME/pokemon-gba-wide:/root/pokemon-gba-wide" \
  -v "/path/to/3ds-kit:/root/3ds-kit:ro" \
  -e FULLDEX_GOOGLE_CLIENT_FILE=/src/fulldex-google-client.txt \
  -e SSR_POKEMON_HUB=ON \
  -e FULLDEX_RELAY_URL=<relay-url> \
  -e SSR_GBA_DIR=/src/gba \
  -e SSR_3DS_LINUX_KIT=/root/3ds-kit \
  -w /src ubuntu:24.04 bash -c '
set -e
export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq cmake ninja-build g++ pkg-config git curl python3 python3-pil file zip \
  g++-mingw-w64-x86-64-posix glslang-tools libvulkan-dev libsdl2-dev libpng-dev zlib1g-dev zsync \
  libx11-dev libxext-dev libxcursor-dev libxi-dev libxfixes-dev libxrandr-dev libxrender-dev libxss-dev \
  libwayland-dev libxkbcommon-dev libdecor-0-dev libegl1-mesa-dev libgles2-mesa-dev libdrm-dev libgbm-dev \
  libasound2-dev libpulse-dev libudev-dev >/dev/null
git config --global --add safe.directory "*"
tools/pc/build_all.sh both "/roms/<your-soulsilver-us.nds>"
'
```

Do not commit the client file, the 3DS kit, or the artifacts. If the 3DS kit is not
available, leave `SSR_3DS_LINUX_KIT` out; the rest of the release is unaffected.

## Android build

Prepare the JDK/Pillow packages and Android SDK/NDK once:

```bash
bash tools/android/setup_deps.sh
```

`setup_deps.sh` installs host packages on Debian/Ubuntu, downloads Google's pinned
command-line tools (SHA-1 verified), installs `platform-tools`, `platforms;android-34`,
`build-tools;34.0.0` and `ndk;27.2.12479018` into `$ANDROID_SDK` (default `~/android-sdk`),
fetches the GBA dependency into `build-gba-work/`, and writes `build-android-deps/env.sh`
with `ANDROID_SDK`, `GBAW_WORK` and `SSR_GBA_DIR`. `tools/android/build_all.sh` (and the
Android test build scripts) load it automatically. Options: `--sdk-dir DIR`, `--deps-dir DIR`,
`--no-packages`, `--no-gba`; override the env path with `FULLDEX_ANDROID_ENV` or
`FULLDEX_ANDROID_DEPS`. SDL2's source is fetched by the build into `build-android-deps/`
with its pinned checksum.

```bash
tools/android/build_all.sh "<your SoulSilver US.nds>"
# or explicitly, overriding the saved SDK path:
ANDROID_SDK=/opt/android-sdk tools/android/build_all.sh "<your SoulSilver US.nds>"
```

Output: `build-android-dist/pokemon-ds-wide-android.apk`.

Optional:

- `SSR_ANDROID_ABIS="arm64-v8a"`: phone-only (default builds `arm64-v8a x86_64`)
- `SSR_ANDROID_KEY=<key.json>`: signing key (default
  `~/.config/pokemon-ds-wide/android-signing-key.json`); keep it, Android only installs
  updates signed with the same key
- `SSR_ANDROID_ICON=<png>`: launcher icon
- `SSR_PC_ART=<folder>`: game-list art
- `SSR_GBA_DIR=<path>`: include GBA (set to `gba` by the setup env; empty for DS-only)
- `GBAW_WORK=<path>`: the GBA work folder (setup default `build-gba-work`)

The first start asks for the ROM folder (uses Android's file access); saves live in a `saves`
folder inside it.

## Apple builds

Both need a Mac, and both consume the `build-gen-tables/` folder produced by the PC build
(addresses only; no ROM is needed on the Mac). Prepare Xcode/SDK tools, CMake 3.21-3.x and
Ninja (installed into `build-{mac,ios}-deps/venv` when missing, with Homebrew as fallback) and
the shared GBA dependency once per target:

```bash
bash tools/mac/setup_deps.sh
bash tools/ios/setup_deps.sh
```

Each setup script verifies the SDK (`iphoneos` requires full Xcode for iOS), fetches mGBA and
the widescreen patches into `build-gba-work/`, and writes `build-{mac,ios}-deps/env.sh` with
`PATH`, `GBAW_WORK` and `SSR_GBA_DIR`. The build scripts load that file automatically
(`FULLDEX_MAC_ENV`/`FULLDEX_IOS_ENV` overrides; options `--deps-dir`, `--no-packages`,
`--no-gba`). CMake still fetches SDL2 and libpng (pinned source) at configure time.

```bash
tools/mac/build_all.sh build-gen-tables [art-folder] [icon]
tools/ios/build_all.sh build-gen-tables [art-folder] [icon]
```

The Mac build writes `build-mac-dist/pokemon-ds-wide-pc-macos-<arm64|x86_64>.zip`; the iOS
build writes `build-ios-dist/pokemon-ds-wide-ios.ipa` (unsigned, for sideloading).
`tools/apple/fetch_gba.sh` remains the release-input helper for CI's packed `gba/` folder and
writes `gba.env` beside the tables. CI runs the compile checks; see
`.github/workflows/mac.yml` and `ios.yml`.

## Switch 1 build

The ROM-free all-games Switch 1 release is built with its own entry point. Prepare the
devkitPro packages, host tools and GBA dependency once:

```bash
bash tools/switch1/setup_deps.sh
bash tools/switch1/build.sh
```

`setup_deps.sh` installs devkitPro packages (`switch-dev`, `switch-sdl2`, `switch-curl`,
`switch-zlib`, `switch-mesa`, `switch-glad`, `switch-ffmpeg`), installs host packages on
Debian/Ubuntu, verifies the Switch FFmpeg AAC decoder, fetches the pinned mGBA checkout and
patches into `build-gba-work/`, and writes `build-switch1-deps/env.sh` (`DEVKITPRO`,
`GBAW_WORK`, and custom FFmpeg include/lib paths if set). `tools/switch1/build.sh` loads it
automatically (`FULLDEX_SWITCH1_ENV`/`FULLDEX_SWITCH1_DEPS` overrides; options `--deps-dir`,
`--no-packages`). Without setup, the build still fetches mGBA itself on its first run.

Prerequisites: Linux or WSL2, Git, CMake, Ninja, Python 3 with Pillow, and devkitPro with
Switch 1 development (`switch-dev`, `switch-sdl2`, `switch-curl`, `switch-zlib`,
`switch-ffmpeg` and the EGL/Mesa portlibs). It uses the toolchain at
`$DEVKITPRO/cmake/Switch.cmake` (normally
`/opt/devkitpro`). The first run fetches the pinned mGBA checkout into
`build-gba-work/mgba` (or `$GBAW_WORK`), applies `gba/patches/mgba-wide.patch`, and copies
`gba/wide-patches/` into `build/patches/`.

- Build directory: `build-switch-all/`
- Outputs: `dist-switch1/pokemon-ds-wide-all-switch.zip` (the release download for
  `/switch/pokemon-ds-wide/`), `dist-switch1/Pokemon Fulldex v<version>.nro`,
  `dist-switch1/fulldex-3ds-player.nro`, and `SHA256SUMS`.
- The build also builds the FullDex 3DS player NRO (`tools/switch/build_player.sh switch`)
  from pinned Toronja Loader v0.2.1 plus `third_party/fulldex-3ds-player/fulldex-player.patch`.
  The first build fetches Toronja Loader and, when devkitPro's portlibs do not provide it,
  `devkitPro/switch-glad` into `build-3ds-player/`; the player is placed at
  `build-3ds-player/out/switch/fulldex-3ds-player.nro` and packaged under
  `/switch/fulldex-3ds-player/fulldex-3ds-player.nro`. The player build requires
  devkitPro's `switch-ffmpeg` package (`sudo dkp-pacman -S switch-ffmpeg`) and fails
  without its `libavcodec.a`, `libavutil.a` and headers; a local FFmpeg build can be
  supplied through `THREEDS_NX_EXTRA_INCLUDE` and `THREEDS_NX_EXTRA_LIBDIR`.
- No game ROM is read: the game tables contain addresses only and no game or artwork files
  are packaged. The Switch 1 HOME Menu forwarder is built into the NRO's romfs.
- Optional environment: `SSR_POKEMON_HUB` (default `ON`), `SSR_GBA_DIR` (default `gba`),
  `GBAW_WORK`, `SSR_JOBS` (default `5`), `SSR_SWITCH_ICON_ALL`/`SSR_SWITCH_ICON`,
  `FULLDEX_3DS_PLAYER_SRC`/`WORK`, `THREEDS_NX_EXTRA_INCLUDE`/`LIBDIR`.
- The version comes from `frontend/version.h`.

For single-game development, `tools/switch/build.sh "<your SoulSilver US.nds>"` and
`tools/switch/build_game.sh` still build one game at a time (fast build:
`SSR_SWITCH_JIT=1` with table-only generation; full build compiles recompiled game code).
Those outputs contain game code and must not be published. Shared scripts live in
`tools/switch/`; the Switch 1 wrapper is `tools/switch1/build.sh` and its notes are in
[`tools/switch1/README.md`](../tools/switch1/README.md).

## Switch 2 build

The ROM-free all-games Switch 2 release has a separate entry point and toolchain. After
installing [devkitPro pacman](https://devkitpro.org/wiki/devkitPro_pacman), run:

```bash
bash tools/switch2/setup_deps.sh
bash tools/switch2/build.sh
```

`setup_deps.sh` installs the devkitPro Switch packages (`switch-dev`, `switch-sdl2`,
`switch-curl`, `switch-zlib`, `switch-mesa`, `switch-glad`, `switch-ffmpeg`), clones and
runs `ouncebrew/ounce-devkit`'s `install.sh` (`libounce`, `libkaihen`, `OunceVK`), installs
the host packages needed for `drakotools`/`uam2` on Debian/Ubuntu, then builds pinned
drakotools, drako3d 0.5.1 and uam2 0.1.0 into the git-ignored `build-switch2-deps/` tree.
It also fetches the shared GBA dependency into `build-gba-work/` (skip with `--no-gba`).
It requires network access and `sudo` for the package installs. It writes
`build-switch2-deps/env.sh`, which `tools/switch2/build.sh` loads automatically
(`FULLDEX_SWITCH2_ENV`/`FULLDEX_SWITCH2_DEPS` overrides a custom folder). Use
`--no-packages` when the system/devkitPro packages are already installed, or
`--jobs N`/`--deps-dir DIR` to adjust the build. See
[`tools/switch2/README.md`](../tools/switch2/README.md) for the pinned revisions and the
manual environment variables (`SSR_UAM`, `SSR_DEKO3D_LIB`, `SSR_DRAKO_INCLUDE`,
`SSR_DRAKO3D_LICENSE`) if not using the setup script.

Prerequisites in short:

- `DEVKITPRO` with the ouncebrew Switch 2 devkit installed: `libounce/cmake/Switch2.cmake`,
  `libounce` libraries, `kaiHEN`, and the Switch 2 portlibs (`portlibs/switch2`, OunceVK),
  plus the shared Switch portlibs (`portlibs/switch`: SDL2, libcurl, zlib). There is no
  Docker fallback for Switch 2.
- `SSR_UAM`: the `uam2` shader compiler executable (built by `setup_deps.sh`).
- `SSR_DEKO3D_LIB`: the Switch 2 `libdrako3d.a` library.
- `SSR_DRAKO_INCLUDE`: the folder containing `drako3d.h`.
- `SSR_DRAKO3D_LICENSE`: drako3d's `LICENSE` (defaults to the generated deps tree).
- Linux, Git, CMake, Ninja, and Python 3 with Pillow. `setup_deps.sh` fetches the pinned mGBA
  checkout into `build-gba-work/mgba` (or `$GBAW_WORK`); the build also fetches it on its first
  run when setup was skipped.
- devkitPro's `switch-ffmpeg` package is required for the FullDex 3DS player's AAC decoder.
  A local FFmpeg build can be supplied through `THREEDS_NX_EXTRA_INCLUDE` and
  `THREEDS_NX_EXTRA_LIBDIR`; the player build fails if its `libavcodec.a` has no
  `ff_aac_decoder`.

`tools/switch2/build.sh` sets `SSR_SWITCH2=1` and calls
`tools/switch/build_switch2_all.sh`. It uses a separate build directory so it never mixes
Switch 1 and Switch 2 objects.

- Build directory: `build-switch2-all/`
- Outputs: `dist-switch2/pokemon-ds-wide-all-switch2.zip` (the Switch 2 release download),
  `dist-switch2/Pokemon Fulldex v<version>.nro`,
  `dist-switch2/Pokemon Fulldex v<version>.nso`,
  `dist-switch2/fulldex-3ds-player.nro`, and `SHA256SUMS`.
- The build also builds the FullDex 3DS player NRO (`tools/switch/build_player.sh switch2`)
  from pinned Toronja Loader v0.2.1 plus `third_party/fulldex-3ds-player/fulldex-player.patch`.
  It uses `SSR_UAM` (the `uam2` compiler), requires `switch-ffmpeg` (or
  `THREEDS_NX_EXTRA_INCLUDE`/`LIBDIR` pointing to a Switch FFmpeg build), and auto-builds
  `devkitPro/switch-glad` into `build-3ds-player/deps` when devkitPro's portlibs do not
  provide it. The player is placed at
  `build-3ds-player/out/switch2/fulldex-3ds-player.nro` and packaged under
  `/switch/fulldex-3ds-player/fulldex-3ds-player.nro`.
- Enabled by default for this all-games build: `SSR_POKEMON_HUB=ON`, the built-in GBA
  player, and `SSR_3DS_TRANSLATOR=ON`. The translator is used by FullDex's on-device 3DS
  preparation for Pokemon Y (`frontend/three_ds_*` and `third_party/fulldex-3ds/`).
  Prepared data goes under `<FullDex folder>/3ds-prepared/`, and playback is handed to the
  player at `/switch/fulldex-3ds-player/fulldex-3ds-player.nro` (built above). The system
  has no HOME Menu forwarder on Switch 2.
- Packaging needs drako3d's `LICENSE`: set `SSR_DRAKO3D_LICENSE`, or have it at
  `$SSR_DRAKO_INCLUDE/../LICENSE` or `../drako3d/LICENSE` beside the repository.
- Optional environment: `SSR_JOBS` (default `5`), `SSR_POKEMON_HUB=OFF`,
  `SSR_GBA_DIR` (default `gba`), `GBAW_WORK`, `SSR_3DS_TRANSLATOR=OFF`,
  `FULLDEX_3DS_PLAYER_SRC`/`WORK`, `THREEDS_NX_UAM2` (defaults to `SSR_UAM`),
  `THREEDS_NX_EXTRA_INCLUDE`/`LIBDIR`. Notes:
  [`tools/switch2/README.md`](../tools/switch2/README.md).

## Tests

```bash
python3 -I -m unittest discover -s tests -p 'test_*.py'
```

Notes:

- The Python tests wrap C++ test programs and compile them, so a C/C++ compiler is required.
  Without `cc`, `test_gba_wide_clip` and similar fail for environmental reasons, not a code
  bug.
- Launcher input tests and the VDF/Steam writer tests live in `tests/`.
- Android instrumentation sources are under `tests/android/`; they need a device or emulator
  and the Android SDK.
- `python3 tests/native_smoke.py --build-dir <dir>` builds the ROM-free synthetic fixture,
  links the embedded data and compiles the native frontend. CI runs it on every push.
- Translation coverage is checked by `tests/test_all_languages.py`, which runs the generators
  with `--check`.

## Box art

### DS

`SSR_PC_ART` folder, `<code>.jpg`, named as for the list's `icons/` folder (IREO, IRBO, IPGE,
IPKE, CPUE, AD…). CMake embeds them into the binary.

### GBA

`gba/art/<name>.jpg` (512×512), names from `gba/frontend/games.h`:

`emerald`, `emeraldlegacy`, `firered`, `leafgreen`, `monomyth`, `radicalred`, `ruby`,
`sapphire`, `ultraviolet`, `unbound`, plus regional/hack variants.

`gba/tools/embed_art.py` builds the header. The art is **not in the repository** (Nintendo
artwork) and `gba/art/` is gitignored. To test with it, extract the 512×512 JPEGs from a
release APK's `lib/arm64-v8a/libmain.so` or supply your own: never commit them.

## How the program fits together

- `melonDS/` is the DS hardware runtime and the 3D renderer (`GPU3D_WideGpu*`, with OpenGL
  through EGL on desktop). It is driven from `frontend/main.cpp`.
- `frontend/` knows what the game is doing (which screen, menu, battle, text box) and
  rearranges the two DS screens into one widescreen picture. Game-specific code is split by
  generation: `bw1.h`, `bw2map.h`, `companion_*` and similar. `frontend/funcwatch.h` reads
  the few function addresses it needs from the player's own ROM at runtime, against the
  tables in `data/funcs/`.
- `frontend/pc_launcher.cpp` is the all-games start screen: game list, ROM folder, box art,
  game options, Hub and cloud saves, Steam shortcuts.
- `runtime/recomp_*` and `gen/` belong to the single-game recompilation path; the all-games
  builds do not use recompiled game code.
- Interface text is generated: `localisation/translations.json` and
  `guide_translations.json` become `frontend/ui_translations.h` and
  `frontend/guide_translations.h` through `tools/localisation/`. See
  [`localisation/README.md`](../localisation/README.md).
- Online features are optional build flags: the Hub (`SSR_POKEMON_HUB`), the theme Gallery
  relay (`FULLDEX_RELAY_URL`) and Google Drive cloud saves (`FULLDEX_GOOGLE_CLIENT_FILE`).
  The client file and users' tokens never enter the repository.
- RetroAchievements use rcheevos (vendored under `frontend/thirdparty/rcheevos`).
- The 3DS games use a separate program under `3ds/program/` (`frontend/n3ds.h`); the PC
  program runs its `--prepare` step once from the player's dump and then launches it. On
  Windows, `tools/pc/usum-addon` is an `SDL2.dll` in front of that program's own for Ultra Sun
  and Ultra Moon's one-screen layout (its `README.txt` has how it works and how it is built).
  On Switch 2 the all-games build also includes the in-process translator (`third_party/fulldex-3ds`,
  EUPL-1.2, from Toronja Loader v0.2.1) for on-device Pokemon Y preparation; playback uses
  `fulldex-3ds-player.nro`, built for both Switch targets from the pinned Toronja Loader
  source plus `third_party/fulldex-3ds-player/fulldex-player.patch`, and the original `.3ds`
  dump remains required for RomFS.
- `frontend/steamgrid_*.h` and `frontend/square_art.h` implement the optional SteamGridDB
  artwork browser (user-supplied key stored beside FullDex, HTTPS requests without redirect
  forwarding, cached local art, and the non-square Fit/Crop prompt). No credentials or
  downloaded Nintendo artwork are committed.

## Coding notes

- C++17, SDL2. Keep changes small and direct; comments in parentheses explain *why*.
- Launcher input: pointer/touch hit-tests the target, focuses it, and activates it; keyboard/
  gamepad navigate focus and activate with A/Enter. Keep `choose()`, the `SDL_FINGER*` handlers
  and the mouse handlers consistent. [`UI-INPUT-MODES.md`](UI-INPUT-MODES.md) describes
  the model.
- Steam `shortcuts.vdf` must stay byte-for-byte identical apart from the edited entry
  (`frontend/vdf.h`, `frontend/steam_shortcuts.h`).
- Do not commit ROMs, saves, keys, the Google client, or Nintendo artwork.

## Branches, issues and PRs

- Work on a branch (`fix/…`, `feature/…`, `docs/…`); never push directly to `main`.
- File bug/feature issues with the templates in `.github/ISSUE_TEMPLATE/`.
- Keep commits focused and describe *why* in the body. Use a short imperative subject.
- Add a `CHANGELOG.md` entry for player-visible changes.
- A PR should say what changed, what was tested, and what was not (no ROM, no device, …).
- Never attach ROMs, saves, credentials or build artifacts to a PR.

## CI

- `.github/workflows/native.yml` runs on every push and PR: unit tests and the native smoke
  build on Ubuntu and macOS, tests on Windows (MSYS2), and a Mac all-in-one compile check.
- `.github/workflows/release.yml` (manual) builds the setup executables for Linux, macOS and
  Windows and their AppImage, and attaches them to a published release.
- `.github/workflows/mac.yml` and `ios.yml` (manual) build the Mac and iOS downloads from
  inputs held in a draft release; no ROM is ever given to a workflow.
- All fixtures are synthetic. Never add a ROM, save, key or game code to CI.

## Release packaging

The release assets are produced by the `tools/*/build_all.sh` scripts (PC, Android, Switch,
Apple):

- `pokemon-ds-wide-pc-windows-x86_64.zip`
- `pokemon-ds-wide-pc-linux-x86_64.tar.gz` and `.AppImage` (+ `.zsync`)
- `pokemon-ds-wide-pc-macos-arm64.zip`, `pokemon-ds-wide-pc-macos-x86_64.zip`
- `pokemon-ds-wide-android.apk`
- `pokemon-ds-wide-ios.ipa`
- `pokemon-ds-wide-all-switch.zip` (Switch 1, `tools/switch1/build.sh`)
- `pokemon-ds-wide-all-switch2.zip` (Switch 2, `tools/switch2/build.sh`)

`tools/updater/write_checksums.py` writes `SHA256SUMS.txt` next to the PC assets, with a
`# fulldex-build <asset> <epoch>` line for each binary so an unchanged asset keeps its build
ID. The AppImage's update information points at the PC release's `.zsync`
(`gh-releases-zsync|mamesj|fulldex|pc-v1|…`), which is how Gear Lever and
AppImageUpdate find new versions. Include the licences the build needs: `LICENSE-mGBA.txt`
when GBA is built in, `LICENSE-SDL2.txt` for the shipped SDL2, and the font licences.

## Testing on a device

- **Steam Deck / Linux handheld:** install the AppImage somewhere stable (Gear Lever, or
  `~/AppImages`), add it as a non-Steam game, and set 3D Resolution to 720P. The program
  writes `game.log` beside the data folder (`~/.local/share/pokemon-ds-wide` when installed
  as an AppImage); watch it over SSH while reproducing a bug. Steam shortcuts point at a
  fixed AppImage path, so replace that file rather than adding a second shortcut.
- **Android:** use `adb logcat` for crashes; app data lives under
  `Android/data/io.github.mamesj.pokemonds/files` unless a saves folder was chosen. Back up
  app data before installing a differently signed test build.
- **Windows:** the data folder is the unzipped folder; `game.log` is written there.

## Troubleshooting

- **`fatal: detected dubious ownership`**: the repo is on a mount owned by another user:
  `git config --global --add safe.directory "$PWD"` (or use `git -c safe.directory=$PWD`).
- **Windows target fails to find MinGW**: install
  `g++-mingw-w64-x86-64-posix`; the script looks for `x86_64-w64-mingw32-g++-posix`.
- **AppImage step fails on Pillow or zsync**: install `python3-pil` and `zsync`.
- **Build says the ROM is not SoulSilver**: the header at offset 12 must be `IPGE`.
- **Two builds fight over `index.lock`**: only run one `build_all.sh` at a time.
- **GBA silently missing**: `SSR_GBA_DIR` was empty or the mGBA work folder had no `mgba/LICENSE`.
  Run `tools/gba/setup_deps.sh` or the platform `setup_deps.sh`, or set `GBAW_WORK` to a
  prepared work folder; the Switch builds default to `build-gba-work/` and fetch mGBA
  automatically.
- **A custom setup folder is not picked up**: set the platform's env override
  (`FULLDEX_PC_ENV`, `FULLDEX_ANDROID_ENV`, `FULLDEX_MAC_ENV`, `FULLDEX_IOS_ENV`,
  `FULLDEX_SWITCH1_ENV`, `FULLDEX_SWITCH2_ENV`) to the generated `env.sh`, or move the setup
  folder to the default `build-*-deps/` location.
- **Switch 2 build cannot find uam2 or drako3d**: set `SSR_UAM`, `SSR_DEKO3D_LIB` and
  `SSR_DRAKO_INCLUDE`; see [Switch 2 build](#switch-2-build).
- **Two Switch builds mix objects**: keep `build-switch-all/` (Switch 1) and
  `build-switch2-all/` (Switch 2) separate; never configure one directory with both toolchains.
- **Switch 2 packaging cannot find drako3d LICENSE**: set `SSR_DRAKO3D_LICENSE` or place the
  drako3d checkout beside FullDex.
- **`/dev/fuse` errors when making the AppImage**: the script sets
  `APPIMAGE_EXTRACT_AND_RUN=1`; if it persists, install AppImage's `appimagetool` on the
  host or run outside the sandbox.

## Rules for every change

### What this repository is

A C++17/SDL2 front end: melonDS (DS games) and mGBA (GBA games, under `gba/`) with a
widescreen renderer, a launcher (`frontend/pc_launcher.cpp`), and Android, iOS, Switch,
macOS, Windows and Linux builds. The player supplies their own ROMs; **no ROMs, saves,
keys or Nintendo artwork are committed**.

Two build paths exist and must not be confused:

- `setup.sh` / `tools/switch/build.sh`: the original ssrecomp path: fetch the
  pokeheartgold decompilation, build one game from the player's ROM, generate recompiled
  C++ and compile it. The result contains game code and stays local.
- `tools/pc/build_all.sh`, `tools/android/build_all.sh`, `tools/mac/build_all.sh`,
  `tools/ios/build_all.sh`, `tools/switch1/build.sh`, `tools/switch2/build.sh`: the
  all-games programs. The SoulSilver ROM is read only for table addresses (and the Switch
  all-games build needs no ROM at all); the downloads contain no game code. These are what
  releases ship. Switch 1 and Switch 2 have separate entry points and use separate build
  directories.

### Hard rules

- **Never commit** ROMs, saves, save states, the Google sign-in client
  (`fulldex-google-client.txt`, `~/.config/pokemon-ds-wide/fulldex-google-client.txt`),
  the SteamGridDB API key (`steamgriddb.key`), signing keys, or Nintendo artwork
  (`gba/art/`). `.gitignore` covers these; run `git status --short` before every commit.
- **Never put game data or generated game code in the repo or CI.** CI fixtures are
  synthetic (`tests/native_smoke.py`); no workflow is given a ROM.
- **Never print, copy or commit credentials.** Refer to credential files by path only.
- **Work on a branch; never commit to `main`.** Push to your fork and open a PR.
- **Do not run two `build_all.sh` builds at once.** They share the `build-decomp-*` Git
  checkouts and will fail on `index.lock` or corrupt each other.
- **Do not modify the user's data folders** (`~/.local/share/pokemon-ds-wide`,
  `~/.config/pokemon-ds-wide`) during a build or test unless the task is explicitly about
  them; test with copied or temporary data.

### Build and test quick reference

All commands run from the repository root.

```bash
# Python/C++ unit tests (what CI runs on every push and PR)
python3 -I -m unittest discover -s tests -p 'test_*.py'

# ROM-free build smoke: generator, embedded-data link, native frontend
python3 tests/native_smoke.py --build-dir /tmp/ssrecomp-smoke

# Generated translation headers must match localisation/*.json
python3 tools/localisation/generate_translations.py --check
python3 tools/localisation/generate_guide_translations.py --check

# Switch 1 / Switch 2 ROM-free all-games builds (after their setup_deps.sh)
tools/switch1/build.sh
bash tools/switch2/build.sh

# PC all-games (one of windows | linux | linux-arm64 | both), after tools/pc/setup_deps.sh
tools/pc/build_all.sh linux "<path-to-soulsilver-us.nds>"

# Android (after tools/android/setup_deps.sh installs the SDK/NDK and writes env.sh)
tools/android/build_all.sh "<path-to-soulsilver-us.nds>"

# GBA dependency only (into build-gba-work/ or --work DIR)
tools/gba/setup_deps.sh

# Single-game native executable
./setup.sh --deps --rom "<path-to-your-rom.nds>"
```

Optional PC flags (see `tools/pc/build_all.sh`): `SSR_PC_ART`, `SSR_PC_ICON`,
`SSR_LINUX_ICON`, `SSR_GBA_DIR`, `GBAW_WORK`, `SSR_POKEMON_HUB`,
`FULLDEX_RELAY_URL`, `FULLDEX_GOOGLE_CLIENT_FILE`, `SSR_3DS_LINUX_KIT`,
`SSR_3DS_WIN_DIR`.

On SteamOS or another immutable system, and on hosts without the build packages, build in
an Ubuntu 24.04 container; `docs/DEVELOPING.md` has the exact recipe. Never install system
packages on the host for a one-off build.

### Verification before you claim a task is done

Run, and report honestly:

1. The tests that cover what you touched (`python3 -I -m unittest discover -s tests -p
   'test_*.py'`, or the specific `test_*.py`).
2. Both translation generators with `--check` if you touched `localisation/` or a
   generated header.
3. `tests/native_smoke.py` if you touched CMake, `runtime/`, `melonDS/`, or the build
   scripts.
4. The actual build target if you changed build scripts, packaging, or a platform layer.
5. `git diff --check` and `git status --short`.

If something could not be run (no ROM, no device, no SDK), say so explicitly instead of
implying it passed.

### Where things are

| Path | What it is |
| --- | --- |
| `frontend/` | C++17/SDL2 front end, launcher (`pc_launcher.cpp`), menus, overlays, companion pages |
| `frontend/ui_translations.h`, `frontend/guide_translations.h` | Generated from `localisation/*.json`; never edit by hand |
| `melonDS/` | DS emulator core |
| `gba/` | GBA player: mGBA with `patches/mgba-wide.patch`, the frontend, wide patches |
| `runtime/` | Recompilation runtime for the single-game path (`recomp_*`) |
| `gen/` | Generated single-game tables and recompiled code (git-ignored) |
| `layouts/` | ROM layouts used by `tools/recomp.py` |
| `localisation/` | Translation catalogues and their README |
| `tools/pc/`, `tools/android/`, `tools/apple/`, `tools/mac/`, `tools/ios/`, `tools/switch/` | Platform builds and packaging (and their `setup_deps.sh` scripts) |
| `tools/gba/` | Shared GBA dependency setup helper (`setup_deps.sh`) |
| `tools/soulsilver/`, `tools/bw1/`, `tools/bw2/`, `tools/platinum/`, `tools/regions/` | Table and per-game address generation |
| `tools/localisation/` | Translation and font generators |
| `tools/updater/` | Release checksums and binary build IDs |
| `tests/` | Python/C++/Android tests and the ROM-free smoke fixture |
| `docs/howto/` | Player-facing install guides |
| `build-*/` | Build output (git-ignored) |

### Style

- C++17, SDL2. Small, direct changes; comments in parentheses explain *why*, not what.
- No unnecessary abstraction; match the surrounding code.
- The launcher has two input paths that must stay in sync: pointer/touch hit-tests the
  target and focuses/activates it; keyboard/gamepad move focus and activate with A/Enter.
  See `choose()` and the `FINGER`/`MOUSE` handlers in `frontend/main.cpp` and
  `frontend/pc_launcher.cpp`.
- Steam shortcuts (`frontend/steam_shortcuts.h`, `frontend/vdf.h`) must preserve the
  user's `shortcuts.vdf` byte for byte apart from the edited entry. Never re-encode the
  whole file.
- Commit subjects are short imperative sentences that say what changed and why, e.g.
  "Guide: the remaining gen 4 HAVE item ids, with a test". Keep commits focused; split
  unrelated work. Add a `CHANGELOG.md` line for player-visible changes.

### Working on a change

- Read the relevant files before editing; do not guess at APIs.
- Make the smallest change that fixes the problem, then verify it as above.
- If a task needs a ROM, a device, or credentials, stop and ask instead of inventing a
  substitute or committing anything sensitive.
- Prefer a separate `git worktree` for long-running side work so you do not disturb a
  build running from the main checkout.
- When you change generated files, change the generator or source JSON and regenerate;
  never edit generated headers directly.

### Environment notes

- The repository may be on a root-owned mount; use `git -c safe.directory=$PWD ...`.
- In rootless Podman the container's root maps to your user, so build output stays owned
  by you; `HOME` inside the container is `/root`.
- The PC build downloads SDL2 for Windows once into `build-pc-deps/`; the Linux AppImage
  needs `zsyncmake` and Python Pillow (`python3-pil`).
- SteamOS updates may disable `sshd`; re-enable it in Desktop Mode if SSH stops.

### References

- `README.md`: player-facing features and installs.
- `docs/DEVELOPING.md`: layouts, build recipes, architecture, release packaging.
- `localisation/README.md`: the translation catalogue and font pipeline.
- `gba/README.md`: the GBA player and its licensing.
- `tools/pc/README.txt`: the PC/Steam Deck download instructions.
- `CHANGELOG.md`: release history.
- `.github/ISSUE_TEMPLATE/`: bug and feature forms.
