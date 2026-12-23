# Switch 2 build

## Quick start (Linux or WSL2)

1. Install [devkitPro pacman](https://devkitpro.org/wiki/devkitPro_pacman) if it is not
   already installed (this provides `dkp-pacman` and `/opt/devkitpro`).
2. From the repository root, run:

   ```bash
   bash tools/switch2/setup_deps.sh
   bash tools/switch2/build.sh
   ```

`setup_deps.sh` pulls and builds all Switch 2-specific prerequisites into
`build-switch2-deps/` (ignored by git; no third-party programs are stored in the
repository) and writes `build-switch2-deps/env.sh`, which `build.sh` loads automatically.

On Debian/Ubuntu (including WSL2) it uses `sudo` to:

- install the devkitPro packages `switch-dev switch-sdl2 switch-curl switch-zlib
  switch-mesa switch-glad switch-ffmpeg`;
- clone and run `ouncebrew/ounce-devkit`'s `install.sh` (adds the `[ounce]` pacman
  repository and installs `libounce`, `libkaihen` and `OunceVK` in `portlibs/switch2`);
- install the host tools needed to build `drakotools` and `uam2`: Git, make,
  CMake, Ninja, Meson >= 1.7 (a local venv is created when the distro Meson is older),
  Python 3 with Mako, flex, bison, Rust/Cargo, bindgen, cbindgen, libclang, SPIRV-Tools,
  zlib, zstd, libdrm and expat development packages.

It then fetches pinned upstream revisions and builds them from source:

- `drakotools` (`drakodef`, `drakomme`) — commit `6569f545…`
- `drako3d 0.5.1` — commit `7ee3311e…`, producing `libdrako3d.a` and `include/drako3d.h`
- `uam2 0.1.0` — commit `57adc810…`, the Switch 2 shader compiler

It also prepares the shared GBA dependency (pinned mGBA source and widescreen patches)
in `build-gba-work/` using `tools/gba/setup_deps.sh` (`--no-gba` skips this).

The generated `build-switch2-deps/env.sh` sets `SSR_UAM`, `SSR_DEKO3D_LIB`,
`SSR_DRAKO_INCLUDE`, `SSR_DRAKO3D_LICENSE` and `GBAW_WORK`. Existing environment
variables take precedence. `setup_deps.sh` requires network access and `sudo` for the
system/devkitPro package steps. Its options are:

```bash
bash tools/switch2/setup_deps.sh --jobs 3
bash tools/switch2/setup_deps.sh --deps-dir /path/to/deps
bash tools/switch2/setup_deps.sh --no-packages   # packages already installed; only fetch/build deps
bash tools/switch2/setup_deps.sh --no-gba        # do not pre-fetch the GBA dependency
```

For a custom `--deps-dir`, set `FULLDEX_SWITCH2_ENV=/path/to/deps/env.sh` (or
`FULLDEX_SWITCH2_DEPS=/path/to/deps`) when running `tools/switch2/build.sh`.

If you prefer to provide the dependencies manually instead of using the script, set:

```bash
export DEVKITPRO=/opt/devkitpro
export SSR_UAM=/path/to/uam2
export SSR_DEKO3D_LIB=/path/to/libdrako3d.a
export SSR_DRAKO_INCLUDE=/path/to/drako3d/include
export SSR_DRAKO3D_LICENSE=/path/to/drako3d/LICENSE
```

## Requirements checked by the build

- `DEVKITPRO` with `libounce/cmake/Switch2.cmake`, `libkaihen`, the Switch 2 portlibs
  (`portlibs/switch2`, OunceVK) and the shared Switch portlibs (`portlibs/switch`: SDL2,
  libcurl, zlib, EGL/Mesa). There is no Docker fallback for Switch 2.
- `switch-ffmpeg` is required for the FullDex 3DS player's AAC decoder; the player build
  fails if its `libavcodec.a`/`libavutil.a`, headers or `ff_aac_decoder` symbol are
  missing.
- `glad` is installed by `setup_deps.sh`; when it is missing from the devkitPro portlibs,
  `build_player.sh` also builds pinned `devkitPro/switch-glad` into `build-3ds-player/`
  automatically.
- Linux, Git, CMake, Ninja, Python 3 with Pillow. `setup_deps.sh` fetches the pinned mGBA
  checkout into `build-gba-work/mgba` (or `$GBAW_WORK`); the first build also fetches it,
  along with Toronja Loader v0.2.1 for the player and the function symbols for the
  ROM-free tables, if setup was skipped.

No game ROM is required for the all-games build.

## Output and options

- Build directory: `build-switch2-all/`
- Output directory: `dist-switch2/`
  - `pokemon-ds-wide-all-switch2.zip` — release archive for `/switch/pokemon-ds-wide/`
  - `Pokemon Fulldex v<version>.nro` and `Pokemon Fulldex v<version>.nso`
  - `fulldex-3ds-player.nro` — the FullDex 3DS playback player NRO
  - `SHA256SUMS`
- The version comes from `frontend/version.h`; no ROMs or saves are packaged.
- The all-games build enables the in-process 3DS translator (`SSR_3DS_TRANSLATOR=ON`)
  used for on-device preparation of the supported Pokemon 3DS games. The build also runs
  `tools/switch/build_player.sh switch2`, which fetches pinned Toronja Loader v0.2.1,
  applies `third_party/fulldex-3ds-player/fulldex-player.patch`, and builds the universal
  player NRO with both renderers using the same `SSR_UAM`/`uam2` compiler. Playback uses
  `/switch/fulldex-3ds-player/fulldex-3ds-player.nro`, included in the release zip and
  near the FullDex NRO in `dist-switch2/`.
- The Switch 1 HOME Menu forwarder is skipped on Switch 2 (HOME MENU ICONS is not
  available yet).
- Optional environment variables: `SSR_JOBS` (default 5), `SSR_POKEMON_HUB=OFF`,
  `SSR_GBA_DIR` (default `gba`), `GBAW_WORK`, `SSR_3DS_TRANSLATOR=OFF`,
  `FULLDEX_3DS_PLAYER_SRC`/`WORK`, `THREEDS_NX_UAM2` (defaults to `SSR_UAM`),
  `THREEDS_NX_EXTRA_INCLUDE`/`LIBDIR` (e.g. a local Switch FFmpeg build).
- `tools/switch2/build.sh` calls `tools/switch/build_switch2_all.sh`, which uses
  `tools/switch/build_game.sh all`. Full developer notes are in
  [`docs/DEVELOPING.md`](../../docs/DEVELOPING.md#switch-2-build).
