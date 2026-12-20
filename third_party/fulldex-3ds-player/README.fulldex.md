# FullDex 3DS player (Toronja Loader patch)

FullDex's playback-only 3DS runtime is built from upstream
[Olmectron/toronja-loader](https://github.com/Olmectron/toronja-loader) tag `v0.2.1`
(commit `4a05d3a6bda60c495b046b4d07947348bf5955a1`) plus the local changes in
`fulldex-player.patch`.

The patch adds:

- the FullDex pause menu styling and layout (tiles, settings pages, Quit dialog, clean
  Nunito font, `port/switch/fulldex_ui/`);
- the blurred paused-game backdrop read back from the presented frame;
- pause-at-VBlank while the menu is open and input suppression when resuming;
- direct boot for games prepared by FullDex (`--fulldex-prepared`);
- build helper support for extra include/lib directories on both Switch targets, so
  devkitPro's `switch-glad`/`switch-ffmpeg` or local builds can be used.

The player is built for both targets by `tools/switch/build_player.sh` (called
automatically by `tools/switch1/build.sh` and `tools/switch2/build.sh`):

```bash
bash tools/switch/build_player.sh switch
bash tools/switch/build_player.sh switch2
```

The build script fetches the pinned Toronja Loader source into `build-3ds-player/`,
applies `fulldex-player.patch`, builds the universal NRO, and places it at
`build-3ds-player/out/<switch|switch2>/fulldex-3ds-player.nro`. Release packaging copies
it into the SD-card layout at `/switch/fulldex-3ds-player/fulldex-3ds-player.nro`.

Licences: Toronja Loader and 3dsrecomp are EUPL-1.2 (`third_party/fulldex-3ds/LICENSE`
and `THIRD_PARTY_LICENSES.md`); the upstream checkout also carries its own `LICENSE` and
`THIRD_PARTY_LICENSES.md`. The player links FFmpeg's libavcodec/libavutil for AAC audio;
devkitPro's `switch-ffmpeg` package (FFmpeg 7.1.x) is built with `--enable-gpl` and is
GPL-2.0-or-later, and the build also accepts a user-supplied Switch FFmpeg build.
No game files are included.

Environment overrides for local development:

- `FULLDEX_3DS_PLAYER_SRC`: an already checked-out and patched Toronja Loader source tree
  (skip fetching/resetting/applying the patch)
- `FULLDEX_3DS_PLAYER_WORK`: work directory (default `build-3ds-player/`)
- `SSR_JOBS` / `FULLDEX_3DS_PLAYER_JOBS`: compile jobs
- `THREEDS_NX_UAM2` (Switch 2): uam2 shader compiler path; defaults to `SSR_UAM`
- `THREEDS_NX_EXTRA_INCLUDE`, `THREEDS_NX_EXTRA_LIBDIR`: extra dependency folders
  (colon-separated), e.g. a local Switch FFmpeg build. devkitPro's `switch-ffmpeg`
  package is a required dependency for the player's AAC decoder; the build fails if
  `libavcodec.a`/`libavutil.a`, their headers, or `ff_aac_decoder` are missing.
  If `glad` is not installed in devkitPro's Switch portlibs, the build script builds
  `devkitPro/switch-glad` into the work folder automatically.
