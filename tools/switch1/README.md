# Switch 1 build

Run from the repository root:

```bash
bash tools/switch1/build.sh
```

This builds the ROM-free all-games application for Nintendo Switch 1 (devkitPro/libnx,
SDL2, deko3d and uam). No game ROM is required: the game tables contain addresses only.
The GBA mGBA checkout pinned by `gba/patches/mgba.commit` is fetched into
`build-gba-work/mgba` (or `$GBAW_WORK`) on the first run, with
`gba/patches/mgba-wide.patch` applied and the files from `gba/wide-patches/` copied
into `build/patches/`.

## Requirements

- Linux or WSL2 with Git, CMake, Ninja, Python 3 with Pillow
- devkitPro with Switch 1 support: `switch-dev`, `switch-sdl2`, `switch-curl`,
  `switch-zlib`, `switch-ffmpeg` (required for the 3DS player's AAC decoder) and Mesa/EGL
  portlibs (`DEVKITPRO`, normally `/opt/devkitpro`)
- Optional: Docker, used automatically for a single-game build when devkitPro is not
  installed locally (the all-games build needs the local devkit for GBA)

## Output and options

- Build directory: `build-switch-all/` (keep Switch 1 and Switch 2 build directories
  separate; do not reuse one for the other toolchain).
- Output directory: `dist-switch1/`
  - `pokemon-ds-wide-all-switch.zip` — release archive for `/switch/pokemon-ds-wide/`
  - `Pokemon Fulldex v<version>.nro` — the same NRO, for local testing
  - `fulldex-3ds-player.nro` — the FullDex 3DS playback player NRO
  - `SHA256SUMS`
- The build also runs `tools/switch/build_player.sh switch`, which fetches pinned Toronja
  Loader v0.2.1, applies `third_party/fulldex-3ds-player/fulldex-player.patch`, and builds
  the universal player NRO (with an automatic switch-glad build if devkitPro portlibs do
  not provide it). `switch-ffmpeg` is required for the AAC decoder; the build fails if its
  libraries/headers or `ff_aac_decoder` are missing. The player is also packaged at
  `/switch/fulldex-3ds-player/fulldex-3ds-player.nro`.
- The version comes from `frontend/version.h`; no ROMs or saves are packaged.
- Optional environment variables: `SSR_POKEMON_HUB=OFF`, `SSR_GBA_DIR` (default `gba`),
  `GBAW_WORK`, `SSR_JOBS`, `SSR_SWITCH_ICON_ALL` or `SSR_SWITCH_ICON` (256×256 JPEG),
  `FULLDEX_3DS_PLAYER_SRC`/`WORK`, `THREEDS_NX_EXTRA_INCLUDE`/`LIBDIR` (e.g. a local
  Switch FFmpeg build).
- `tools/switch/build.sh` and `tools/switch/build_game.sh` also build the older
  single-game Switch targets from your own ROM; their output contains game code and
  must stay local.
- Shared helpers remain under `tools/switch/`; the Switch 2 entry point is
  `tools/switch2/build.sh`. Full developer notes are in [`docs/DEVELOPING.md`](../../docs/DEVELOPING.md#switch-1-build).
