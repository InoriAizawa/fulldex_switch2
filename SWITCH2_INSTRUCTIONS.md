# FullDex Switch 2 — Developer Build and Test Instructions

This document is the operational companion to `SWITCH2_README.md` and `SWITCH2_PORT_CHANGES.md`. It covers environment setup, exact build commands, deployment, hardware tests, expected logs, known limitations, and the rule for keeping Switch 2 work separate from Switch 1.

---

## 1. Prerequisites

### Host tools

- Linux (or WSL2) x86_64 host
- `git`, `cmake` ≥ 3.16 (3.31.6 used locally), `ninja`, `python3`, `pkg-config`
- devkitPro Switch toolchain: `switch-dev` (devkitA64 GCC, libnx, switch-tools: `nacptool`, `elf2nro`, `uam`, `deko3d`)
- devkitPro Switch portlibs: `switch-sdl2`, `switch-zlib`, `switch-curl` (the existing FullDex Switch dependencies; SDL2/zlib/curl still come from the shared `portlibs/switch` tree)

### Switch 2 additions

The Switch 2 toolchain is selected by `$DEVKITPRO/libounce/cmake/Switch2.cmake` and requires:

| Component | Location / symbol | Notes |
|---|---|---|
| libounce | `$DEVKITPRO/libounce/cmake/Switch2.cmake`, `$DEVKITPRO/libounce/include`, `$DEVKITPRO/libounce/lib/libnx.a`, `$DEVKITPRO/libounce/default_icon.jpg` | Switch 2 libnx/libounce; defines `NINTENDO_SWITCH2`, `NINTENDO_SWITCH`, `__SWITCH__`, `__SWITCH2__`. Also provides CPU flags `-mcpu=cortex-a78c+crypto`. |
| OunceVK | `$DEVKITPRO/portlibs/switch2/lib/{libEGL.a,libglapi.a,libdrm_nouveau.a,libGLESv2.a}` and pkg-config files | OpenGL/GLES-on-Vulkan (Zink/NVK) used by SDL and FullDex's GL 3D paths. Must be found before `portlibs/switch/lib` EGL libraries. |
| switch2 pkg-config | `$DEVKITPRO/portlibs/switch2/bin/aarch64-none-elf-pkg-config` | Searches `portlibs/switch2/lib/pkgconfig` then `portlibs/switch/lib/pkgconfig`. |
| libkaihen | `$DEVKITPRO/portlibs/switch2/lib/libkaihen.a` / linker script + `include/kaihen.h` | Provides `jitCreate`, `jitGetRwAddr`, `jitGetRxAddr`, `jitTransitionToWritable`, `jitClose`, `kaihenJitPublishRanges`, `KaihenJitRange` via `kaihen-jit.o`. Linked with `-lkaihen` before `-lnx`. |
| drako3d | `$DEVKITPRO/libounce/include/drako3d.h`, `$DEVKITPRO/libounce/lib/libdrako3d.a` | deko3d's Switch 2 successor; same C API (`dk*` names). Linked as `drako3d` and headers included instead of `<deko3d.h>` under `__SWITCH2__`. Used for the GPU3D probe; the actual wide-GPU backend on Switch 2 is OpenGL due to an OunceVK/drako3d coexistence issue. |
| uam2 | `$DEVKITPRO/tools/bin/uam2` | Compiles the project's GLSL shaders to DKSH at build time (same CLI/output as Switch 1 `uam`). |
| libuam2rt | `$DEVKITPRO/portlibs/switch2/lib/libuam2rt.a`, headers, pkg-config | Runtime shader helper for uam2; installed with the Switch 2 devkit. |

The Switch 2 devkit also uses a custom Rust/NAK build only when rebuilding uam2/drako3d from source; not needed for normal FullDex builds.

### This development VM's local layout

On the machine where the port was developed, devkitPro is user-local under `~/opt/devkitpro-root/opt/devkitpro` (no `/opt` write access). Activate the environment with:

```bash
source ~/opt/fulldex-switch-env.sh
```

`~/opt/bin/fulldex-switch` is a wrapper that bind-mounts that tree at `/opt/devkitpro` inside a private namespace so tools/portlib files that hard-code `/opt/devkitpro` work:

```bash
~/opt/bin/fulldex-switch <command...>
```

On a normal system with devkitPro at `/opt/devkitpro`, you do not need the wrapper; just ensure `DEVKITPRO=/opt/devkitpro` and `$DEVKITPRO/tools/bin` is on `PATH`.

### Required source inputs / working folders

- **ROM for `all` target:** Pokemon SoulSilver (US, header `IPGE`) is required by `tools/switch/build_game.sh all <rom>` to generate/validate function tables (unless `gen/sources.cmake` already exists). The ROM is only read locally for addresses/tables; generated `gen/` and `build-gen-tables/` are ignored and must never be published.
- **GBA integration:** `SSR_GBA_DIR` must point at FullDex's `gba/` folder (the folder containing `frontend/embed.h`). The GBA/mGBA build uses `GBAW_WORK` (default `$HOME/pokemon-gba-wide`) containing:
  - `$GBAW_WORK/mgba` — mGBA source with the project's widescreen patch applied (LICENSE must exist)
  - `$GBAW_WORK/build/patches` — prebuilt widescreen `.ips`/`.safety` patch files (or set `GBAW_PATCHES_H` to a prepared `patches.h`)
- **Home Menu forwarder:** built only for Switch 1; skipped automatically on `SSR_SWITCH2=1`.

---

## 2. Building

### 2.1 Main all-games build (DS + GBA, recommended)

From the repository root:

```bash
rm -rf build-switch-all/gba-localised

# Standard devkitPro install:
export SSR_SWITCH2=1
export SSR_GBA_DIR="$PWD/gba"
export GBAW_WORK="$HOME/pokemon-gba-wide"
bash tools/switch/build_game.sh all /path/to/pokemon-soulsilver-us.nds
```

On the development VM (non-`/opt` devkitPro), the exact working command was:

```bash
rm -rf /home/vboxuser/fulldex/build-switch-all/gba-localised
~/opt/bin/fulldex-switch bash -c \
  'export SSR_SWITCH2=1 SSR_GBA_DIR=/home/vboxuser/fulldex/gba; \
   cd /home/vboxuser/fulldex && \
   bash tools/switch/build_game.sh all /home/vboxuser/opt/ipge-header.bin'
```

Replace `/home/vboxuser/opt/ipge-header.bin` with the path to a real SoulSilver US ROM (or a ROM header file accepted by your local setup) and `/home/vboxuser/fulldex` with your clone path.

**Important:** `build-switch-all/gba-localised/` is a generated copy of `gba/frontend/*` used for localisation. Delete it before rebuilding GBA changes, otherwise the build may reuse stale localized copies of `main.cpp` and fail to pick up edits.

### 2.2 Outputs

```text
build-sd/switch/pokemon-ds-wide/pokemon-ds-wide.nro
build-sd/switch/pokemon-ds-wide/LICENSE.txt
build-sd/switch/pokemon-ds-wide/LICENSE-Noto.txt
build-sd/switch/pokemon-ds-wide/FONT-LICENSES.txt
build-sd/switch/pokemon-ds-wide/HOW-TO.txt
build-sd/switch/pokemon-ds-wide/LICENSE-mGBA.txt   # when SSR_GBA_DIR is set
build-sd/switch/pokemon-ds-wide/roms/              # empty folder marker
build-sd/pokemon-ds-wide-all-switch.zip
build-sd/SHA256SUMS.txt
```

The zip contains only the program, licences and empty `roms/` folder (no ROMs, saves, generated tables or keys).

### 2.3 Direct build script usage

`tools/switch/build.sh` is the underlying build entry point and supports `SSR_SWITCH2=1`. Typical direct invocation used by `build_game.sh` (from the `all` branch):

```bash
SSR_SWITCH2=1 \
SSR_SWITCH_JIT=1 \
SSR_SWITCH_BUILD=build-switch-all \
SSR_SWITCH_GEN="$PWD/build-gen-tables" \
SSR_SWITCH_ROMFS="$PWD/build-switch-all/romfs" \
SSR_ALL_GAMES=ON \
SSR_NRO_TITLE="Pokémon Fulldex" \
bash tools/switch/build.sh
```

Individual game targets also accept `SSR_SWITCH2=1` via `tools/switch/build_game.sh` (`bw`, `hgss`, `platinum`, `soulsilver`, `black2`, etc.). `bw` and `platinum` need no user ROM but fetch decompilation symbol files from GitHub on first use.

### 2.4 What `SSR_SWITCH2=1` changes in the build

- Toolchain file: `$DEVKITPRO/libounce/cmake/Switch2.cmake` instead of `$DEVKITPRO/cmake/Switch.cmake` (in `tools/switch/build.sh`, `tools/switch/build_game.sh`, `tools/bw1/build_switch.sh`, `tools/bw2/build_switch.sh`, `tools/switch/build_forwarder.sh`).
- Requires `switch2` pkg-config and inserts `portlibs/switch2/lib/pkgconfig` before `portlibs/switch/lib/pkgconfig` when running with a relocated devkitPro.
- CMake option `SSR_SWITCH2=ON`, which:
  - links `kaihen` into `ssrecomp`
  - searches `portlibs/switch2/lib` first for `EGL`, `glapi`, `drm_nouveau`
  - finds `drako3d` in `libounce/lib` and `uam2` in `tools/bin`
  - uses `libounce/default_icon.jpg` as default icon
- `tools/switch/build_game.sh all` skips building the HOME Menu forwarder on Switch 2.
- The Switch 2 toolchain defines `__SWITCH__` **and** `__SWITCH2__`; all `#ifdef __SWITCH2__` code activates, while existing `#ifdef __SWITCH__` code still compiles.

---

## 3. Deploying to a Switch 2

1. Build or copy the test NRO.
2. On the SD card, use the folder layout:

```text
/switch/pokemon-ds-wide/
    pokemon-ds-wide.nro
    LICENSE*.txt
    HOW-TO.txt
    roms/                 # DS ROMs (.nds); GBA ROMs (.gba) here or in a GBA subfolder
    saves/                # created automatically
    settings.cfg          # DS settings
    gba-settings.ini      # GBA settings (synced from DS settings on GBA launch)
    game.log              # current run log
    game-previous.log     # previous run log (kept for analysis)
```

3. Launch `/switch/pokemon-ds-wide/pokemon-ds-wide.nro` through kaiHEN's Homebrew Menu (or copy the all-in-one zip contents to the SD root as instructed by `HOW-TO.txt`).
4. DS games run through the built-in melonDS core; GBA games are listed alongside DS games when built with SSR_GBA_DIR and launch the embedded GBA player.

---

## 4. Hardware test procedure

Use a clean test sequence and collect logs after the session. The launcher keeps the previous log as `game-previous.log`, so either copy both or rename logs between tests.

### 4.1 DS JIT + 3D test (Platinum and BW family)

1. Launch a DS game that uses the melonDS JIT path (Black/White/Black 2/White 2; Platinum also uses JIT for non-recompiled mode; check `[switch] emulation: JIT`).
2. Confirm boot and gameplay render 3D graphics; wait at least 600 frames (the wide-GPU self-disable marker only clears after 600 successful frames).
3. Check logs for JIT startup/publish and perf lines:
   - `[switch] emulation: JIT`
   - `[switch] the JIT is running`
   - `[jit] Switch 2 jitCreate (<bytes>) calling...`
   - `[jit] Switch 2 jitCreate (<bytes>): 0x0`
   - `[jit] staging base offset <n> (thunks <n>)`
   - `[jit] fast memory: off (Switch 2: code-memory syscalls blocked)`
   - optional `[jit-diag] publish #... off=... size=... rc=0x0` for early publishes / offsets >= `0x1C00000`
   - `[perf] ... emulate ... present ...` showing normal frame pacing
   - `[gpu3d] on: ...` or `[widegpu] ...` and `[widegpu-diag] GL_VERSION=... RENDERER=...` with no repeated `main framebuffer incomplete` / `final framebuffer incomplete`
4. If `jitCreate` fails (for example not launched under kaiHEN), expect interpreter fallback rather than a crash; check `[jit] Switch 2 jitCreate ... : 0x...` and absence of publish errors.

#### JIT notes for debugging

- `[jit] ... publish (...) failed: 0x...` followed by abort indicates kaiHEN rejected a range publish; the code deliberately aborts because executing stale RX bytes would run the Reset BRK fill or old code.
- `[jit-diag] publish #...` logs the first 60 publishes and any publish at offset >= `0x1C00000`; use this to distinguish thunk publish, block publishes and Reset publish.
- Fastmem is intentionally disabled on Switch 2; do not expect `[jit] fast memory: ...` setup lines, only `[jit] fast memory: off (Switch 2: code-memory syscalls blocked)`.
- `LiteralOptimizations = false` is currently forced under `__SWITCH2__` in `frontend/main.cpp`; literal load optimizations are therefore off for Switch 2 JIT games. Remove/disable that diagnostic only deliberately after JIT validation.

### 4.2 GBA widescreen + audio test (Emerald and other GBA titles)

1. Set `ASPECT RATIO` in settings to `16:9` (or `auto` with `gba-settings.ini` widescreen value) before launching, and also test launching without changing anything to confirm startup widescreen.
2. Launch Emerald (or other GBA title). Confirm:
   - Game boots and renders;
   - Widescreen starts correctly at 16:9 (no toggle needed);
   - `[gba] renderer: ... output ...` and `[gba] display: widescreen=... scaling=... vsync=... hd=... lcd=... colour=... zoom=...` appear;
   - `[gba] sound: audren 48000 Hz, 6 x 1024 samples`
   - `[gba] audren voice 32917 Hz (game 32768 Hz)` (rate shown may round; game rate 32768)
   - every 60 game frames: `[gba-audio] audren submits=<n> waits=<n> skips=<n> safety=<n> busy=<x>/6`
   - every 300 pictures: `[gba-perf] ... pictures, ... game frames: run ... draw ... present ... loop ... ms ... lock=... per=...`
   - `[gba-realtime] ...` summary when exiting game / run
3. Play 20–30 seconds at normal speed, including an area with visible widescreen; then briefly try fast-forward (2x/3x) and return to 1x.
4. Collect `/switch/pokemon-ds-wide/game.log` and `game-previous.log`.

#### What to look for in GBA audio logs

- Normal speed expected: `submits` increases steadily, `waits` and `safety` stay near 0 (a rare wait when emulation briefly catches up is fine), `busy` mostly 0–2 of 6, no `[gba-audio] ring` or SDL queue lines on Switch 2.
- `waits` rising continuously or `safety` > 0: wave buffers not recycling / voice stalled; capture full log and check `[gba] audren voice` line.
- `skips` rising during normal play: `audrenFastForward` flag stuck or fast-forward/tap-slow state; check whether `ff`/`ff_mute` settings are active.
- Audio glitch persists despite clean audren logs: compare with reference GBA-kaiHEN NRO (`~/Documents/Switch2-Build/mgba-kaiHEN-reference.nro`, if available) and inspect `[gba-perf]` / CPU scheduling; direct audren path intentionally has no host resampler and no SDL audio thread.
- Fast-forward sound is silent on Switch 2 direct audren path; this is expected for now (`skips` increases during fast-forward). Normal play should not skip.

#### GBA display/VSYNC notes

- `VSYNC` setting (DISPLAY > VSYNC, default ON) controls SDL `PRESENTVSYNC` and swap interval; OFF uses clock pacing and disables `lockToVsync`.
- If widescreen does not start correctly, check `gba/frontend/main.cpp` ordering around `mCoreLoadConfig`, `mCoreConfigSetIntValue("gba.wideExtra")`, `reloadConfigOption`, and `setVideoBuffer`. It must apply `wideExtra` after config load and before video buffer creation.
- `gba/frontend/patches.h` contains embedded widescreen patches; no external GBA shader files are needed. Shader caches on SD are under `sdmc:/config/ouncevk/shader-cache/` and app `shadercache`.

### 4.3 Optional diagnostics / env switches

- `GBAW_TEST_REALTIME`, `GBAW_TEST_CLOCK`, `GBAW_TEST_GPU`, `GBAW_TEST_DEXQUERY`, `GBAW_TEST_SCRIPT`: existing GBA test hooks (see `gba/frontend/main.cpp` header comments).
- `SSR_WIDE_GPU=0/1`: force wide-GPU setting for DS games.
- `SSR_WIDE_CORE0=0`: keep widescreen helper threads off core 0 (via `ssrecomp.cfg` `wide_core0=0` also supported).
- `SSR_JIT_NOFASTMEM=1`: existing testing switch to run JIT without fastmem on platforms where fastmem is available (Switch 2 already has fastmem off).
- GBA audio dump: `GBAW_AUDIO_DUMP=file` on SDL audio platforms (not Switch 2 audren path).

---

## 5. Known issues and current limitations

| Area | Current behavior / limitation |
|---|---|
| GBA normal-speed audio | Latest source uses direct `audren` (audren4 test binary). Hardware validation pending at the time of writing; earlier SDL callback/ring builds had a glitch despite healthy ring logs. |
| GBA fast-forward audio | Silent in direct audren path (`audrenFastForward` clears/skips mGBA audio buffers); no fast-forward music in this mode. |
| Switch 2 HOME Menu forwarder | Not built/supported; `build_game.sh all` removes `romfs/forwarder` and launcher reports missing loader. |
| Switch 2 fastmem | Disabled because kaiHEN game-role policy blocks code-memory syscalls; JIT uses checked memory accesses. Performance is slightly lower than fastmem but hardware logs show JIT works. |
| Switch 2 JIT literal optimizations | Disabled by diagnostic flag in `frontend/main.cpp`; keep unless explicitly validated. |
| Switch 2 3D backend | Uses OpenGL (OunceVK/Zink/NVK) for wide-GPU and DS 3D; drako3d device creation poisons later OunceVK/Vulkan enumeration on hardware. drako3d remains linked for the GPU3D probe test. |
| 3D diagnostics | `GPU3D_WideGpu_GL.cpp` logs `[widegpu-diag]` status/errors on every target creation (Switch 2); useful for bring-up, can be trimmed later. |
| CPU boost | Existing DS frontend `FastClock` code remains from upstream Switch behavior; GBA audio work is independent of clock boosts. Do not add clock boosts as an audio workaround. |
| Untracked backup files | `gba/frontend/main-audio4-queue-backup.cpp`, `main-audio5-ring-backup.cpp`, `main-callback-backup.cpp` existed in the original development working tree as snapshots and are intentionally **not** part of this publish clone. They are not compiled (only `gba/frontend/main.cpp` is in `GBAW_SOURCES`). |

---

## 6. Code organization and separate Switch 2 files

**Rule: never overwrite or replace Switch 1 files or paths.** Preserve all existing Switch 1 behavior behind default builds. When adding or moving Switch 2 code:

1. **Prefer new Switch 2-specific files** over large inline additions to shared files. Suggested layout for a strict separation pass:
   - `frontend/switch2/gba_audren.cpp` / `.h` — `OpenAudren`, `CloseAudren`, `AudrenStartGame`, `AudrenStopGame`, `AudrenPostAudioBuffer`, audren constants/state. Currently inline in `gba/frontend/main.cpp` under `#if defined(__SWITCH2__)`.
   - `melonDS/src/ARMJIT_A64/ARMJIT_Switch2.cpp` / `.h` (or `ARMJIT_Compiler_Switch2.cpp`) — `g_jit`, `SsrJitRelease`, `PublishJitRange`, Switch 2 code-memory init helper. Currently inline in `ARMJIT_Compiler.cpp` under `__SWITCH2__`.
   - `melonDS/src/GPU3D_WideGpu_Switch2.cpp` / `.h` — Switch 2 backend selection/diagnostics/GLES depth fallback. Currently split inline in `GPU3D_WideGpu.cpp` and `GPU3D_WideGpu_GL.cpp`.
   - `frontend/switch2/glcontext_switch2.cpp` (or keep the thread-safe version gated) — per-thread EGL contexts if Switch 1 must stay byte-identical. Currently `frontend/glcontext.cpp` is shared code.
   - Build option helpers can live in `cmake/Switch2.cmake` included from `CMakeLists.txt` under `if(SSR_SWITCH2)`.
2. **Shared files should contain only minimal guarded wiring** (`#ifdef __SWITCH2__` / `if(SSR_SWITCH2)`) if new files cannot avoid it. Never delete or alter existing Switch 1 code paths.
3. **Keep `SSR_SWITCH2=0` as the default** so a normal build reproduces upstream Switch 1 behavior. Test that a Switch 1 configure still selects `cmake/Switch.cmake`, `deko3d`/`uam`, `svcMapProcessCodeMemory` JIT memory, SW fastmem setup, SDL audio and the forwarder.
4. **Currently shared (non-`__SWITCH2__`) changes to review before strict separation:** `frontend/glcontext.cpp` (thread-safe EGL rewrite), `frontend/switch_platform.cpp` (`MoveMainThread` in GBA launch), `melonDS/src/GPU3D_WideGpu_GL.cpp` (`SsrHelperThreadStart(1)` under `__SWITCH__`), and non-audren `gba/frontend/main.cpp` additions (VSYNC setting/logs, timing/perf logs, precise pacing, SDL prefill/queue diagnostics, widescreen config ordering fix). See `SWITCH2_PORT_CHANGES.md` §1 for the exact list. Decide whether each belongs in a new Switch 2 file or is a desirable cross-platform fix.

---

## 7. Git / publishing workflow

From the repository root (or the prepared publish clone):

```bash
git status --short
git diff --stat origin/main
git log --oneline origin/main..switch2-port
```

- The working source changes are already applied to this clone's `switch2-port` branch from upstream `main` (`d13ee949642113e8871d70e11a21832c0d170e0e`).
- **Do not commit** `gen/`, `build-*/`, `build-sd/`, `build-gen-tables/`, `build-decomp-*`, `roms/`, `saves/`, `*.nds`, `*.gba`, `*.sav`, `*.state`, `*.ips` outputs generated locally, `gba-localised/`, keys/tokens, firmware, logs, or test artifacts. `.gitignore` already excludes generated build outputs; verify `git status` before committing.
- The untracked backup `.cpp` files from the original working tree are not included in the publish clone.
- To push for review to the developer's repository once credentials/remote access are confirmed:

```bash
# from the prepared clone, after confirming the remote and credentials
git push -u origin switch2-port
# or push to a fork/remote and open a pull request against main
```

Check with the repository owner which destination is wanted (branch on `mamesj/fulldex` vs a fork/PR) and ensure GitHub authentication is configured. No credentials/tokens are stored in this repository.

### Recommended logical commit split

If reconstructing commits, keep the history grouped by subsystem so it is reviewable:

1. Build system: `CMakeLists.txt`, `tools/switch/*.sh`, `tools/bw1/build_switch.sh`, `tools/bw2/build_switch.sh`.
2. Frontend/platform/API: `frontend/dekoprobe.cpp`, `frontend/switch_forwarder.cpp`, `frontend/switch_platform.cpp`.
3. JIT: `melonDS/src/ARMJIT_A64/ARMJIT_Compiler.{cpp,h}`, `ARMJIT_LoadStore.cpp`, `ARMJIT_Memory.cpp`, `NDS.cpp`, plus the JIT literal diagnostic hunk in `frontend/main.cpp`.
4. 3D rendering: `melonDS/src/GPU3D_WideGpu.cpp`, `GPU3D_WideGpu_Deko.cpp`, `GPU3D_WideGpu_GL.cpp`, `frontend/glcontext.cpp`, wide-GPU threading hunk in `frontend/main.cpp`, CMake 3D hunks if not already in build commit.
5. GBA: `gba/frontend/main.cpp` (audren, widescreen fix, VSYNC/pacing/diagnostics).
6. Docs: `SWITCH2_README.md`, `SWITCH2_INSTRUCTIONS.md`, `SWITCH2_PORT_CHANGES.md`.

Never include build artifacts, ROMs, saves, keys, or generated game code in any commit.
