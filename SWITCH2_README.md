# Pokémon FullDex — Nintendo Switch 2 port (`switch2-port` branch)

This branch ports FullDex to **Nintendo Switch 2** using **libounce**, **OunceVK (Zink/NVK)**, **drako3d**, and **kaiHEN's libnx JIT API**. It is based on upstream `main` at commit `d13ee949642113e8871d70e11a21832c0d170e0e` (`https://github.com/mamesj/fulldex`).

The Switch 1 build remains the default: every Switch 2 build requires `SSR_SWITCH2=1`, and the Switch 2 toolchain defines `__SWITCH2__` in addition to `__SWITCH__`.

## Documents in this branch

| File | Purpose |
|---|---|
| `SWITCH2_README.md` | This overview: status, architecture summary, quick build and deploy. |
| `SWITCH2_INSTRUCTIONS.md` | Full developer/operator guide: devkit setup, build commands, SD card layout, hardware test matrix, expected logs, known issues, and rules for isolating Switch 2 code. |
| `SWITCH2_PORT_CHANGES.md` | Complete code-change reference against the clean upstream revision, with every diff hunk shown and explained (build system, frontend, GBA, JIT, 3D). |

Do not overwrite or replace Switch 1 files or docs. These are new Switch 2-specific documents; `README.md` and all existing Switch 1 files are untouched.

## Current status

| Area | State |
|---|---|
| Switch 2 build/toolchain (`SSR_SWITCH2=1`, libounce/Switch2.cmake, drako3d/uam2, `-lkaihen`, OunceVK EGL) | Integrated and building. |
| DS JIT on Switch 2 (kaiHEN `Jit` API, range publishing, staging offset fix, interpreter fallback, fastmem disabled) | Implemented; previously confirmed working on hardware (`[switch] the JIT is running`, normal perf frames). |
| DS 3D rendering on Switch 2 (OpenGL/Zink backend, `GL_DEPTH24_STENCIL8`, per-thread EGL contexts, wide-GPU worker thread) | Implemented; previously confirmed working on hardware after the GL context fix. |
| GBA in the `all` build (mGBA + widescreen patches) | Implemented; runs and renders on hardware. |
| GBA widescreen startup (16:9 `auto` without toggling) | Fixed (`gba.wideExtra` applied after `mCoreLoadConfig` via `reloadConfigOption` before `setVideoBuffer`). |
| GBA audio | Latest code uses direct libnx `audren` with mGBA `postAudioBuffer` (six 1024-sample native-rate wave buffers, ~32,917 Hz voice, 48 kHz renderer), matching the clean GBA-kaiHEN reference design. Earlier SDL callback/ring builds had a normal-speed glitch; the audren build (`audren4` test binary) was built but is **pending hardware validation** at the time of writing. |
| Switch 2 HOME Menu forwarder | Skipped: forwarder is Switch 1-only (`elf2nso`/`.npdm` + Homebrew Menu handoff), no kaiHEN equivalent yet. |
| Switch 2 GBA fast-forward sound | Silent in the direct audren path (normal-speed audio is prioritized). |
| Switch 2 JIT literal optimizations | Disabled by a leftover diagnostic (`jit.LiteralOptimizations = false` under `__SWITCH2__`); revisit once JIT stability is confirmed. |

The most recent local test binary built from this source was `pokemon-ds-wide-Switch2-GBA-audren4.nro` (SHA256 `754e2b5e3281476f8629e2aa147e2e47c2bfe8edec1f1c640f3a213a881bf06c`) with zip `pokemon-ds-wide-all-switch-Switch2-GBA-audren4.zip` (SHA256 `049f5a1511e77045788c88806ebcced58722eb111c848055d2940924f9ecaf70`). Binaries are build artifacts and are **not** committed to this repository.

## High-level change summary

1. **Build system** (`CMakeLists.txt`, `tools/switch/*.sh`, `tools/bw*/build_switch.sh`): adds `SSR_SWITCH2`; selects libounce `Switch2.cmake`; links `kaihen`; searches switch2 portlibs for EGL/glapi/drm_nouveau first; uses drako3d/uam2; uses libounce default icon; skips the Switch 1 forwarder on Switch 2.
2. **JIT** (`melonDS/src/ARMJIT_A64/ARMJIT_Compiler.{cpp,h}`, `ARMJIT_LoadStore.cpp`, `ARMJIT_Memory.cpp`, `NDS.cpp`): replaces forbidden `svcMapProcessCodeMemory` with libnx `Jit` API; publishes compiled ranges in ≤64 KiB pieces through `kaihenJitPublishRanges`; cleans dcache first; includes the post-thunks staging base offset; transitions to writable before compile; publishes thunks and Reset BRK fill; aborts on failed publish; disables fastmem; falls back to interpreter if `jitCreate` fails; releases `Jit` on exit.
3. **3D rendering** (`melonDS/src/GPU3D_WideGpu.cpp`, `GPU3D_WideGpu_Deko.cpp`, `GPU3D_WideGpu_GL.cpp`, `frontend/glcontext.cpp`, `frontend/main.cpp`): Switch 2 uses the OpenGL (Zink/NVK) wide-GPU backend instead of drako3d because creating a drako3d device breaks OunceVK/Vulkan enumeration; uses OpenGL ES-compatible `GL_DEPTH24_STENCIL8`; adds framebuffer diagnostics; enables the wide-GPU GL worker thread on Switch 2; makes EGL contexts per-thread with mutex-protected creation and one-time GLAD loading so DS 3D and wide 3D can run on separate threads; GL worker placed on helper cores.
4. **GBA** (`gba/frontend/main.cpp`, `frontend/switch_platform.cpp`): direct `audren` audio path, `VSYNC` setting, startup/resume SDL prefill, queue/perf/realtime diagnostics, precise clock pacing, widescreen config ordering fix, main-thread move before GBA launch.
5. **Platform/API fixes** (`frontend/switch_forwarder.cpp`, `frontend/dekoprobe.cpp`): libounce NACP field path, `<drako3d.h>` include.

For every exact change and explanation, see `SWITCH2_PORT_CHANGES.md`.

## Quick start (build)

On a machine with devkitPro + libounce/OunceVK/libkaihen/drako3d/uam2 installed:

```bash
export SSR_SWITCH2=1
export SSR_GBA_DIR="$PWD/gba"

# The `all` target needs a Pokemon SoulSilver (US, IPGE) ROM for table addresses.
# It is read locally to generate tables; never commit generated game code or ROMs.
bash tools/switch/build_game.sh all /path/to/pokemon-soulsilver-us.nds
```

Outputs:

```text
build-sd/switch/pokemon-ds-wide/pokemon-ds-wide.nro
build-sd/pokemon-ds-wide-all-switch.zip
```

Copy `build-sd/switch` to the SD card root. On the Switch 2, launch `/switch/pokemon-ds-wide/pokemon-ds-wide.nro` under kaiHEN / Homebrew Menu.

See `SWITCH2_INSTRUCTIONS.md` for exact prerequisites, this VM's local devkit wrapper, deploy layout, and the hardware test procedure.

## Ground rules for further work

- **Do not override Switch 1 files or paths.** Keep Switch 1 behavior intact; use `#ifdef __SWITCH2__` / `SSR_SWITCH2` or add **new Switch 2-specific files** and include them only in Switch 2 builds. See `SWITCH2_INSTRUCTIONS.md` §"Code organization and separate Switch 2 files".
- **Never commit ROMs, saves, keys, firmware, generated game tables/code, or build artifacts.** Keep `gen/`, `build-*/`, `build-sd/`, `*.nds`, `*.gba`, `*.sav`, `*.state` out of git.
- **Use logical commits** on `switch2-port`; do not squash unrelated subsystems together.
