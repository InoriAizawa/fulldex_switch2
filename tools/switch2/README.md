# Switch 2 build

Run from the repository root:

```bash
export DEVKITPRO=/opt/devkitpro
export SSR_UAM=/path/to/uam2
export SSR_DEKO3D_LIB=/path/to/libdrako3d.a
export SSR_DRAKO_INCLUDE=/path/to/drako3d/include
bash tools/switch2/build.sh
```

This builds the ROM-free all-games application for Nintendo Switch 2 using libounce,
kaiHEN, SDL2, drako3d and uam2. No game ROM is required. The GBA mGBA checkout pinned by
`gba/patches/mgba.commit` is fetched into `build-gba-work/mgba` (or `$GBAW_WORK`) on
the first run, with `gba/patches/mgba-wide.patch` applied.

## Requirements

- Linux with Git, CMake, Ninja, and Python 3 with Pillow
- devkitPro plus the ouncebrew Switch 2 devkit (`libounce`, `kaiHEN`, `portlibs/switch2`
  with OunceVK) and the devkitPro Switch portlibs used by both consoles (SDL2, libcurl,
  zlib). `build_game.sh` checks for `libounce/cmake/Switch2.cmake`,
  `portlibs/switch2/bin/aarch64-none-elf-pkg-config` and
  `portlibs/switch/lib/libSDL2.a`. There is no Docker fallback for Switch 2.
- devkitPro's `switch-ffmpeg` package (`sudo dkp-pacman -S switch-ffmpeg`) is required
  for the FullDex 3DS player's AAC decoder; the player build fails without its
  `libavcodec.a`, `libavutil.a`, headers and `ff_aac_decoder` symbol. A local Switch FFmpeg
  build can be supplied through `THREEDS_NX_EXTRA_INCLUDE` / `THREEDS_NX_EXTRA_LIBDIR`.
- drako3d for Switch 2: headers containing `drako3d.h` and the `libdrako3d.a` library,
  built separately with the drako3d Switch 2 toolchain (see
  <https://github.com/ouncebrew/drako3d>). Point `SSR_DRAKO_INCLUDE` at its `include`
  folder and `SSR_DEKO3D_LIB` at the library.
- uam2, the shader compiler: point `SSR_UAM` at an executable or wrapper that runs
  `uam2` with the same command line as the Switch 1 `uam` tool.
- For packaging, a copy of drako3d's `LICENSE` is needed inside the release zip. The
  script looks at `SSR_DRAKO3D_LICENSE`, then `$SSR_DRAKO_INCLUDE/../LICENSE`, then
  `../drako3d/LICENSE` beside this repository.

Switch 1 and Switch 2 use different toolchains and must use separate build directories.

## Output and options

- Build directory: `build-switch2-all/`
- Output directory: `dist-switch2/`
  - `pokemon-ds-wide-all-switch2.zip` — release archive for `/switch/pokemon-ds-wide/`
  - `Pokemon Fulldex v<version>.nro` and `Pokemon Fulldex v<version>.nso`
  - `fulldex-3ds-player.nro` — the FullDex 3DS playback player NRO
  - `SHA256SUMS`
- The version comes from `frontend/version.h`; no ROMs or saves are packaged.
- The all-games build enables the in-process 3DS translator (`SSR_3DS_TRANSLATOR=ON`)
  used for on-device preparation of Pokemon Y. The build also runs
  `tools/switch/build_player.sh switch2`, which fetches pinned Toronja Loader v0.2.1,
  applies `third_party/fulldex-3ds-player/fulldex-player.patch`, and builds the universal
  player NRO with both renderers using the same `SSR_UAM`/`uam2` compiler (and automatic
  switch-glad build when needed). Playback uses `/switch/fulldex-3ds-player/fulldex-3ds-player.nro`,
  included in the release zip and near the FullDex NRO in `dist-switch2/`.
- The Switch 1 HOME Menu forwarder is skipped on Switch 2 (HOME MENU ICONS is not
  available yet).
- Optional environment variables: `SSR_JOBS` (default 5), `SSR_POKEMON_HUB=OFF`,
  `SSR_GBA_DIR` (default `gba`), `GBAW_WORK`, `SSR_3DS_TRANSLATOR=OFF`,
  `FULLDEX_3DS_PLAYER_SRC`/`WORK`, `THREEDS_NX_UAM2` (defaults to `SSR_UAM`),
  `THREEDS_NX_EXTRA_INCLUDE`/`LIBDIR` (e.g. a local Switch FFmpeg build).
- `tools/switch2/build.sh` calls `tools/switch/build_switch2_all.sh`, which uses
  `tools/switch/build_game.sh all`. Full developer notes are in
  [`docs/DEVELOPING.md`](../../docs/DEVELOPING.md#switch-2-build).
