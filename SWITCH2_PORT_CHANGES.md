# FullDex Nintendo Switch 2 Port — Complete Change Reference

**Purpose:** This document describes every source change made to the FullDex codebase for the Nintendo Switch 2 port. It is written so another developer (or their AI coding assistant) can understand, audit, or reproduce the port from a clean clone.

**Repository:** `https://github.com/mamesj/fulldex`
**Base revision compared against:** `d13ee949642113e8871d70e11a21832c0d170e0e` (the clean upstream HEAD of `origin/main` at the time of writing)
**Working branch:** `switch2-port`
**State at time of writing:** in the publish clone these changes are committed on branch `switch2-port` on top of `origin/main` (`d13ee949642113e8871d70e11a21832c0d170e0e`); the original development tree had the same source changes uncommitted. No switch 1 source files were replaced wholesale; most changes are guarded by `__SWITCH2__` / `SSR_SWITCH2`. The three untracked GBA audio snapshot files from the development tree are intentionally not included in the publish clone. See the "Switch 1 preservation and separate Switch 2 files" section below for the exact rule and the list of currently shared/unguarded changes.

---

## 0. Quick facts and reading guide

### How the changes are organized

1. **Build system, tooling and Switch 2 platform wiring** — how a Switch 2 build is selected, linked, packaged and launched.
2. **General application/frontend changes** — header/API fixes, thread placement, GL context handling, MoveMainThread, GBA frontend.
3. **JIT changes** — complete detail of the kaiHEN/libnx JIT memory model, publishing, staging offset, fallback and fastmem disable.
4. **3D rendering changes** — complete detail of the OpenGL/Zink fallback, depth/stencil format fix, framebuffer diagnostics, per-thread EGL contexts and wide-GPU threading.
5. **Switch 1 preservation / separate Switch 2 files** — what is guarded, what is shared, and how to split Switch 2-only code into new files if strict file separation is required.

Every diff block below is copied verbatim from `git diff` against the clean upstream revision. Each hunk is explained in prose before or after the diff.

### File summary (20 modified tracked files, 3 untracked backup files)

| File | Switch 2 purpose | Guarded by `__SWITCH2__` / `SSR_SWITCH2`? |
|---|---|---|
| `CMakeLists.txt` | Switch 2 toolchain/lib selection: `-lkaihen`, OunceVK EGL libs, drako3d/uam2, libounce icon | Yes (`if(SSR_SWITCH2)`) |
| `frontend/dekoprobe.cpp` | `<drako3d.h>` include for Switch 2 GPU probe | Yes (`#ifdef __SWITCH2__`) |
| `frontend/glcontext.cpp` | Per-thread EGL/GL context support needed by DS 3D + widescreen GL worker | Shared implementation (thread-safe; no `__SWITCH2__` guard) |
| `frontend/main.cpp` | Disable JIT literal optimizations on Switch 2 (diagnostic); enable wide-GPU GL worker thread on Switch 2 | Yes (both hunks) |
| `frontend/switch_forwarder.cpp` | libounce NACP language-entry field access (`lang_data.lang`) | Yes (`#ifdef __SWITCH2__`) |
| `frontend/switch_platform.cpp` | Move main thread before launching GBA player | Unconditional (inside existing GBA launch branch) |
| `gba/frontend/main.cpp` | Direct libnx `audren` audio path; VSYNC setting; widescreen startup fix; pacing/perf diagnostics; SDL audio diagnostics | Mixed: audren/vsync pieces guarded, several shared fixes/diagnostics |
| `melonDS/src/ARMJIT_A64/ARMJIT_Compiler.cpp` | kaiHEN `Jit` API code memory, range publishing, staging offset, fatal publish checks | Yes (`__SWITCH2__`) |
| `melonDS/src/ARMJIT_A64/ARMJIT_Compiler.h` | `JitBroken`, `JitStagingBaseOffset`, `PublishJitRange`, `IsJitBroken()` | Yes (`__SWITCH2__` members, `IsJitBroken` returns false elsewhere) |
| `melonDS/src/ARMJIT_A64/ARMJIT_LoadStore.cpp` | Publish patched code region after `RewriteMemAccess` | Yes (`__SWITCH2__`) |
| `melonDS/src/ARMJIT_Memory.cpp` | Disable Switch fastmem setup on Switch 2 (avoids fatal code-memory syscalls) | Yes (`__SWITCH2__`) |
| `melonDS/src/GPU3D_WideGpu.cpp` | Choose OpenGL backend on Switch 2 instead of drako3d (OunceVK coexistence workaround) | Yes (`__SWITCH2__ && OGLRENDERER_ENABLED`) |
| `melonDS/src/GPU3D_WideGpu_Deko.cpp` | `<drako3d.h>` include under Switch 2 | Yes (`__SWITCH2__`) |
| `melonDS/src/GPU3D_WideGpu_GL.cpp` | GL ES-compatible `GL_DEPTH24_STENCIL8`, framebuffer diagnostics, worker thread affinity | Mixed (`__SWITCH2__` format/diagnostics, `__SWITCH__` thread start) |
| `melonDS/src/NDS.cpp` | Interpreter fallback if Switch 2 JIT creation failed | Yes (`__SWITCH2__`) |
| `tools/bw1/build_switch.sh` | Choose Switch 2 CMake toolchain when `SSR_SWITCH2=1` | Yes (default `0` preserves Switch 1) |
| `tools/bw2/build_switch.sh` | Choose Switch 2 CMake toolchain when `SSR_SWITCH2=1` | Yes (default `0` preserves Switch 1) |
| `tools/switch/build.sh` | Switch 2 toolchain validity, pkg-config path, cache invalidation, CMake flag | Yes (default `0` preserves Switch 1) |
| `tools/switch/build_forwarder.sh` | Forwarder build picks Switch 2 toolchain if requested | Yes |
| `tools/switch/build_game.sh` | Switch 2 detection/validation, no Docker fallback, skip Switch 1-only forwarder | Yes |
| `gba/frontend/main-audio4-queue-backup.cpp` | Untracked snapshot of earlier GBA audio experiment | Not compiled, not part of build |
| `gba/frontend/main-audio5-ring-backup.cpp` | Untracked snapshot of previous GBA audio5 main | Not compiled, not part of build |
| `gba/frontend/main-callback-backup.cpp` | Untracked snapshot of earlier callback+mCoreSync experiment | Not compiled, not part of build |

---

## 1. Switch 1 preservation and separate Switch 2 files

### Rule for applying these changes to a clean copy

**Do not replace or overwrite Switch 1 source files with Switch 2 versions.** Every Switch 2 behavior must preserve the existing Switch 1 path. The safest pattern is:

- Keep Switch 1 code under the existing code path (`SSR_SWITCH2` defaults to `0`, `__SWITCH2__` is only defined by the Switch 2 toolchain/platform).
- Put new Switch 2 implementation code behind `#ifdef __SWITCH2__` / `#if defined(__SWITCH2__)`, or in new files whose names clearly identify Switch 2, and add those files to the build only when `SSR_SWITCH2` is on.
- **Prefer new separate files** for Switch 2-only subsystems rather than placing large new implementations inline in shared files. In the current working tree the Switch 2 audio implementation is inline in `gba/frontend/main.cpp`, the JIT implementation is inline in `ARMJIT_Compiler.cpp`, and the 3D/GL work is inline in `glcontext.cpp` and `GPU3D_WideGpu_GL.cpp`, because those were added incrementally during hardware bring-up. A clean port that must keep Switch 1 files completely untouched should extract those blocks into new Switch 2 files (for example `frontend/switch2/gba_audren.cpp`, `melonDS/src/ARMJIT_A64/ARMJIT_Switch2.cpp`, `melonDS/src/GPU3D_WideGpu_Switch2.cpp`, `frontend/switch2/glcontext_switch2.cpp`) and leave only the minimal guarded call sites in shared files.
- **Do not copy the untracked `*-backup.cpp` files** into the build or commit them unless intentionally archiving history; CMake compiles only `gba/frontend/main.cpp`.

### Important: changes that currently touch shared (non-`__SWITCH2__`) code

The following current changes are **not** Switch 2-guarded and therefore also affect other platforms or Switch 1. They should be reviewed before claiming Switch 1 is byte-identical:

- `frontend/glcontext.cpp`: the entire per-thread EGL context rewrite is shared code (it replaces global EGL state with `thread_local` state, adds mutexes and context destruction). It is required for Switch 2 because Switch 2 uses two GL contexts on two threads, but it is a platform-neutral improvement that also changes Switch 1/PC EGL behavior. If strict Switch 1 isolation is required, create a separate Switch 2 GL context implementation file or guard the new implementation with `__SWITCH2__` and keep the old implementation for Switch 1.
- `gba/frontend/main.cpp` (non-audren parts): the new `vsync` setting, settings UI entry, renderer/display logging, `[gba-perf]` timing log, `[gba-realtime]` logging, precise deadline pacing, `PrefillAudio()` for SDL platforms, SDL audio queue diagnostics, `mCoreLoadConfig`/`reloadConfigOption` widescreen ordering fix, and audio-queue feedback branch are shared with Switch 1/PC/Android/iOS. The audren audio block, Switch 2 buffer size, and SDL audio subsystem exclusion are guarded by `__SWITCH2__`.
- `frontend/switch_platform.cpp`: `MoveMainThread()` before GBA launch is unconditional inside the GBA launch branch (not `__SWITCH2__`-guarded), so it also applies to a Switch 1 build with GBA built in.
- `melonDS/src/GPU3D_WideGpu_GL.cpp`: `SsrHelperThreadStart(1)` in the GL worker `Run()` is guarded by `#ifdef __SWITCH__` (both Switch generations), while the depth format and diagnostics are `__SWITCH2__`-guarded.
- `tools/switch/build_forwarder.sh` and `tools/bw1`/`tools/bw2` scripts only branch on `SSR_SWITCH2`; with the default `0` their behavior is identical to Switch 1.

---

## 2. Build system and tooling changes

### 2.1 `CMakeLists.txt`

#### What changed and why

1. **New `SSR_SWITCH2` option** (`option(SSR_SWITCH2 ... OFF)`), automatically set when the CMake platform is `NINTENDO_SWITCH2` (which `libounce/cmake/Switch2.cmake` sets and which also defines the `__SWITCH2__` preprocessor symbol). This lets every build gate Switch 2 behavior without changing Switch 1 defaults.
2. **Link `kaihen` for `ssrecomp`** when `SSR_SWITCH2`: libounce's `Jit` API calls through `libkaihen.a`, which is a linker script naming `kaihen-jit.o`. It provides `jitCreate`, `jitGetRwAddr`, `jitGetRxAddr`, `jitTransitionToWritable`, `jitClose`, and `kaihenJitPublishRanges`. It must be linked before `-lnx` (the target link ordering does this).
3. **EGL/GL libraries:** on Switch 2, `find_library` searches `$DEVKITPRO/portlibs/switch2/lib` first, then `portlibs/switch/lib`. Switch 2's OunceVK portlibs provide `libEGL.a`, `libglapi.a`, and `libdrm_nouveau.a` (Zink/GL-on-Vulkan); searching `switch2` first avoids accidentally linking the Switch 1 Mesa/EGL libraries. Switch 1 still searches `portlibs/switch/lib` only.
4. **GPU backend library/compiler:** on Switch 2, find `drako3d` in `$DEVKITPRO/libounce/lib` and shader compiler `uam2` in `$DEVKITPRO/tools/bin`; Switch 1 continues to find `deko3d` in `$DEVKITPRO/libnx/lib` and `uam` in tools. drako3d keeps the deko3d C API (`dk*` names) and its header is `<drako3d.h>`; uam2 takes the same GLSL input and emits DKSH. Both produce the same `SSR_DEKO_OUT` shader headers and `SSR_DEKO3D` define, so the existing wide-GPU/deko test build wiring works.
5. **Default NRO icon:** Switch 2 uses `$DEVKITPRO/libounce/default_icon.jpg`; Switch 1 uses `$DEVKITPRO/libnx/default_icon.jpg`.

#### Exact diff

````diff
diff --git a/CMakeLists.txt b/CMakeLists.txt
index 54c5407..33a7fed 100644
--- a/CMakeLists.txt
+++ b/CMakeLists.txt
@@ -72,6 +72,17 @@ else()
     set(SSR_SWITCH OFF)
 endif()

+# Nintendo Switch 2 (libounce) instead of Switch 1: the Switch2.cmake toolchain sets
+# NINTENDO_SWITCH2 (and defines __SWITCH2__), and the build scripts pass -DSSR_SWITCH2=1.
+# Differences from the Switch 1 build: the low-level GPU library is drako3d (uam2 shaders),
+# EGL libraries come from the Switch 2 portlibs (OunceVK) first, the app links -lkaihen for
+# the JIT provider, and the default NRO icon is libounce's. Everything else (SDL2 from the
+# Switch portlibs, zlib, libcurl, elf2nro packing) is shared.
+option(SSR_SWITCH2 "Build for Nintendo Switch 2 (libounce) instead of Switch 1" OFF)
+if(NINTENDO_SWITCH2)
+    set(SSR_SWITCH2 ON)
+endif()
+
 option(SSR_MACOS_SOURCE_DEPS "Build SDL2 and libpng for the selected macOS target" ${APPLE})
 if(SSR_SWITCH)
     # SDL2 from devkitPro's portlibs (the switch-sdl2 package), linked statically with what it
@@ -187,6 +198,12 @@ elseif(SSR_SWITCH)
     # executable below. Like the Android app it holds the player's own game, so it is built
     # on the player's PC and never shared. No libpng: screenshots are a desktop test aid.
     add_executable(ssrecomp ${SSRECOMP_SOURCES} frontend/switch_platform.cpp frontend/theme_pack.cpp)
+    if(SSR_SWITCH2)
+        # The JIT provider: libounce's Jit API calls kaihen-jit.o through weak hooks, and
+        # kaihenJitPublishRanges lives there. libkaihen.a is a linker script naming that
+        # object, so plain -lkaihen (before -lnx below) is enough.
+        target_link_libraries(ssrecomp PRIVATE kaihen)
+    endif()
     # main.cpp includes <SDL2/SDL.h>, so the folder above SDL2's own is needed too.
     pkg_get_variable(SDL2_INCLUDEDIR sdl2 includedir)
     target_include_directories(ssrecomp PRIVATE melonDS/src frontend runtime "${SSR_GENERATED_DIR}" "${SDL2_INCLUDEDIR}" ${SDL2_STATIC_INCLUDE_DIRS})
@@ -201,7 +218,11 @@ elseif(SSR_SWITCH)
         # EGL and Mesa (SDL's OpenGL ES drawing uses them too; named here in case its
         # pkg-config file does not pass them on).
         foreach(lib EGL glapi drm_nouveau)
-            find_library(SSR_SWITCH_${lib} ${lib} HINTS "${DEVKITPRO}/portlibs/switch/lib")
+            if(SSR_SWITCH2)
+                find_library(SSR_SWITCH_${lib} ${lib} HINTS "${DEVKITPRO}/portlibs/switch2/lib" "${DEVKITPRO}/portlibs/switch/lib")
+            else()
+                find_library(SSR_SWITCH_${lib} ${lib} HINTS "${DEVKITPRO}/portlibs/switch/lib")
+            endif()
             if(SSR_SWITCH_${lib})
                 target_link_libraries(ssrecomp PRIVATE "${SSR_SWITCH_${lib}}")
             endif()
@@ -213,8 +234,15 @@ elseif(SSR_SWITCH)
     # which compiles its shaders, written in GLSL, at build time; they are then built into the
     # program as arrays): the widescreen world on the graphics chip (melonDS/src/GPU3D_WideGpu.h)
     # and a test of deko3D (frontend/dekoprobe.cpp).
-    find_library(SSR_DEKO3D_LIB deko3d HINTS "${DEVKITPRO}/libnx/lib")
-    find_program(SSR_UAM uam HINTS "${DEVKITPRO}/tools/bin" NO_CMAKE_FIND_ROOT_PATH)
+    if(SSR_SWITCH2)
+        # drako3d is deko3d's Switch 2 successor: same C API (dk*), library in libounce's
+        # lib folder, shaders compiled by uam2 (same command line and DKSH output).
+        find_library(SSR_DEKO3D_LIB drako3d HINTS "${DEVKITPRO}/libounce/lib")
+        find_program(SSR_UAM uam2 HINTS "${DEVKITPRO}/tools/bin" NO_CMAKE_FIND_ROOT_PATH)
+    else()
+        find_library(SSR_DEKO3D_LIB deko3d HINTS "${DEVKITPRO}/libnx/lib")
+        find_program(SSR_UAM uam HINTS "${DEVKITPRO}/tools/bin" NO_CMAKE_FIND_ROOT_PATH)
+    endif()
     if(SSR_DEKO3D_LIB AND SSR_UAM)
         set(SSR_DEKO_OUT "${CMAKE_CURRENT_BINARY_DIR}/deko_shaders")
         file(MAKE_DIRECTORY "${SSR_DEKO_OUT}")
@@ -309,13 +337,18 @@ elseif(SSR_SWITCH)
         find_package(ZLIB REQUIRED)
         target_link_libraries(ssrecomp PRIVATE ZLIB::ZLIB)
     endif()
+    if(SSR_SWITCH2)
+        set(SSR_DEFAULT_ICON "${DEVKITPRO}/libounce/default_icon.jpg")
+    else()
+        set(SSR_DEFAULT_ICON "${DEVKITPRO}/libnx/default_icon.jpg")
+    endif()
     add_custom_target(ssrecomp_nro ALL
         COMMAND "${CMAKE_COMMAND}"
             "-DNACPTOOL=${SSR_NACPTOOL}" "-DELF2NRO=${SSR_ELF2NRO}"
             "-DELF=$<TARGET_FILE:ssrecomp>" "-DOUT=${CMAKE_CURRENT_BINARY_DIR}/ssrecomp.nro"
             "-DNACP=${CMAKE_CURRENT_BINARY_DIR}/ssrecomp.nacp"
             "-DTITLE=${SSR_NRO_TITLE}" "-DVERSION=${SSR_NRO_VERSION}"
-            "-DICON=${CMAKE_CURRENT_BINARY_DIR}/icon.jpg" "-DDEFAULT_ICON=${DEVKITPRO}/libnx/default_icon.jpg"
+            "-DICON=${CMAKE_CURRENT_BINARY_DIR}/icon.jpg" "-DDEFAULT_ICON=${SSR_DEFAULT_ICON}"
             "-DROMFS=${SSR_SWITCH_ROMFS}"
             -P "${CMAKE_CURRENT_SOURCE_DIR}/tools/switch/make_nro.cmake"
         DEPENDS ssrecomp
````

### 2.2 `tools/bw1/build_switch.sh` and `tools/bw2/build_switch.sh`

Both scripts now read `SSR_SWITCH2` (default `0`), choose `libounce/cmake/Switch2.cmake` when it is `1` and the original `cmake/Switch.cmake` otherwise, validate that chosen toolchain exists, and pass `-DSSR_SWITCH2="$SWITCH2"` to CMake. This keeps the existing Switch 1 BW1/BW2 builds exactly as before when `SSR_SWITCH2` is unset.

#### Exact diff

````diff
diff --git a/tools/bw1/build_switch.sh b/tools/bw1/build_switch.sh
index 84ce145..70dfb17 100755
--- a/tools/bw1/build_switch.sh
+++ b/tools/bw1/build_switch.sh
@@ -16,13 +16,17 @@ HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
 cd "$HERE"
 DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
 export DEVKITPRO
+# SSR_SWITCH2=1: Switch 2 toolchain (libounce) instead of Switch 1.
+SWITCH2="${SSR_SWITCH2:-0}"
+if [ "$SWITCH2" = 1 ]; then TC_PATH="libounce/cmake/Switch2.cmake"; else TC_PATH="cmake/Switch.cmake"; fi
 BUILD=build-switch-bw1

-[ -f "$DEVKITPRO/cmake/Switch.cmake" ] || { echo "devkitPro's Switch toolchain is not in $DEVKITPRO" >&2; exit 1; }
+[ -f "$DEVKITPRO/$TC_PATH" ] || { echo "devkitPro's Switch toolchain ($TC_PATH) is not in $DEVKITPRO" >&2; exit 1; }
 # Configured every time, so that an older build folder picks up new options (the JIT).
 cmake -S . -B "$BUILD" -G Ninja \
-    -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/Switch.cmake" \
+    -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/$TC_PATH" \
     -DCMAKE_BUILD_TYPE=Release \
+    -DSSR_SWITCH2="$SWITCH2" \
     -DSSR_GENERATED_DIR="$HERE/tools/bw2/stubgen" \
     -DSSR_NRO_TITLE="${SSR_NRO_TITLE:-Pokemon Black}" \
     -DSSR_JIT=ON
````

````diff
diff --git a/tools/bw2/build_switch.sh b/tools/bw2/build_switch.sh
index dccb104..04beda7 100755
--- a/tools/bw2/build_switch.sh
+++ b/tools/bw2/build_switch.sh
@@ -18,15 +18,19 @@ HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
 cd "$HERE"
 DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
 export DEVKITPRO
+# SSR_SWITCH2=1: Switch 2 toolchain (libounce) instead of Switch 1.
+SWITCH2="${SSR_SWITCH2:-0}"
+if [ "$SWITCH2" = 1 ]; then TC_PATH="libounce/cmake/Switch2.cmake"; else TC_PATH="cmake/Switch.cmake"; fi
 BUILD="${SSR_SWITCH_BUILD:-build-switch-bw2}"
 TITLE="${SSR_NRO_TITLE:-Pokemon Black 2}"
 ROMFS="${SSR_SWITCH_ROMFS:-}"

-[ -f "$DEVKITPRO/cmake/Switch.cmake" ] || { echo "devkitPro's Switch toolchain is not in $DEVKITPRO" >&2; exit 1; }
+[ -f "$DEVKITPRO/$TC_PATH" ] || { echo "devkitPro's Switch toolchain ($TC_PATH) is not in $DEVKITPRO" >&2; exit 1; }
 # Configured every time, so that an older build folder picks up new options (the JIT).
 cmake -S . -B "$BUILD" -G Ninja \
-    -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/Switch.cmake" \
+    -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/$TC_PATH" \
     -DCMAKE_BUILD_TYPE=Release \
+    -DSSR_SWITCH2="$SWITCH2" \
     -DSSR_GENERATED_DIR="$HERE/tools/bw2/stubgen" \
     -DSSR_NRO_TITLE="$TITLE" \
     -DSSR_SWITCH_ROMFS="$ROMFS" \
````

### 2.3 `tools/switch/build.sh`

- Selects the Switch 2 toolchain path when `SSR_SWITCH2=1`.
- Adds explicit checks for `libounce/cmake/Switch2.cmake` and `portlibs/switch2/bin/aarch64-none-elf-pkg-config`; failure messages explain the missing Switch 2 devkit/portlibs.
- When building outside `/opt/devkitpro`, the generated `pkg-config-switch` wrapper now includes `portlibs/switch2/lib/pkgconfig` ahead of `portlibs/switch/lib/pkgconfig` for Switch 2 builds, so OunceVK's `.pc` files win while Switch 1 portlibs remain available as fallback (SDL2, zlib, curl).
- The CMake cache invalidation test now checks the selected toolchain path (`$TC_PATH`) so changing between Switch 1 and Switch 2 toolchains reconfigures cleanly.
- Both the JIT and non-JIT CMake configure lines pass `-DSSR_SWITCH2="$SWITCH2"`.

#### Exact diff

````diff
diff --git a/tools/switch/build.sh b/tools/switch/build.sh
index 00576b2..67ef21f 100755
--- a/tools/switch/build.sh
+++ b/tools/switch/build.sh
@@ -23,6 +23,10 @@ HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
 cd "$HERE"
 DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
 export DEVKITPRO
+# SSR_SWITCH2=1: Nintendo Switch 2 (libounce's Switch2.cmake toolchain, drako3d/uam2,
+# -lkaihen JIT provider) instead of Switch 1. Unset: the Switch 1 build, unchanged.
+SWITCH2="${SSR_SWITCH2:-0}"
+if [ "$SWITCH2" = 1 ]; then TC_PATH="libounce/cmake/Switch2.cmake"; else TC_PATH="cmake/Switch.cmake"; fi
 JIT="${SSR_SWITCH_JIT:-0}"
 if [ "$JIT" = 1 ]; then
     BUILD="${SSR_SWITCH_BUILD:-build-switch-jit}"
@@ -36,10 +40,16 @@ say() { printf '\n== %s\n' "$*"; }
 fail() { printf '\nerror: %s\n' "$*" >&2; exit 1; }

 # The toolchain.
-[ -f "$DEVKITPRO/cmake/Switch.cmake" ] ||
-    fail "devkitPro's Switch toolchain is not in $DEVKITPRO. Install devkitPro, then: sudo dkp-pacman -S switch-dev switch-sdl2"
+[ -f "$DEVKITPRO/$TC_PATH" ] ||
+    fail "devkitPro's Switch toolchain ($TC_PATH) is not in $DEVKITPRO. Install devkitPro, then: sudo dkp-pacman -S switch-dev switch-sdl2"
 [ -f "$DEVKITPRO/portlibs/switch/lib/libSDL2.a" ] ||
     fail "SDL2 for the Switch is missing: sudo dkp-pacman -S switch-sdl2"
+if [ "$SWITCH2" = 1 ]; then
+    [ -f "$DEVKITPRO/libounce/cmake/Switch2.cmake" ] ||
+        fail "libounce is missing in $DEVKITPRO: install the Switch 2 devkit (ouncebrew/ounce-devkit)"
+    [ -f "$DEVKITPRO/portlibs/switch2/bin/aarch64-none-elf-pkg-config" ] ||
+        fail "Switch 2 portlibs are missing: install ouncevk from the ounce pacman repository"
+fi
 for tool in cmake ninja; do
     command -v "$tool" >/dev/null || fail "$tool is not installed (sudo apt install cmake ninja-build)"
 done
@@ -71,9 +81,11 @@ fi
 PKGCONF=()
 if [ "$(realpath -m "$DEVKITPRO")" != /opt/devkitpro ]; then
     mkdir -p "$BUILD"
+    PKGCONF_LIBDIR="$DEVKITPRO/portlibs/switch/lib/pkgconfig"
+    [ "$SWITCH2" = 1 ] && PKGCONF_LIBDIR="$DEVKITPRO/portlibs/switch2/lib/pkgconfig:$PKGCONF_LIBDIR"
     cat > "$BUILD/pkg-config-switch" <<PKG
 #!/bin/sh
-export PKG_CONFIG_DIR= PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$DEVKITPRO/portlibs/switch/lib/pkgconfig"
+export PKG_CONFIG_DIR= PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$PKGCONF_LIBDIR"
 export PKG_CONFIG_SYSROOT_DIR="${DEVKITPRO%/opt/devkitpro}"
 exec pkg-config --static "\$@"
 PKG
@@ -82,7 +94,7 @@ PKG
 fi
 # A build folder made with devkitPro in another place (in Docker, say) starts again: CMake keeps
 # the compilers it found the first time.
-if [ -f "$BUILD/CMakeCache.txt" ] && ! grep -q "^CMAKE_TOOLCHAIN_FILE:[A-Z]*=$DEVKITPRO/cmake/Switch.cmake\$" "$BUILD/CMakeCache.txt"; then
+if [ -f "$BUILD/CMakeCache.txt" ] && ! grep -q "^CMAKE_TOOLCHAIN_FILE:[A-Z]*=$DEVKITPRO/$TC_PATH\$" "$BUILD/CMakeCache.txt"; then
     say "devkitPro is somewhere else now: configuring $BUILD from the start"
     rm -rf "$BUILD/CMakeCache.txt" "$BUILD/CMakeFiles"
 fi
@@ -92,8 +104,9 @@ if [ "$JIT" = 1 ]; then
     # (Configured every time, so that an older build folder picks up new options.)
     [ -f "$GEN/sources.cmake" ] || fail "no generated tables in $GEN"
     cmake -S . -B "$BUILD" -G Ninja "${PKGCONF[@]}" \
-        -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/Switch.cmake" \
+        -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/$TC_PATH" \
         -DCMAKE_BUILD_TYPE=Release \
+        -DSSR_SWITCH2="$SWITCH2" \
         -DSSR_GENERATED_DIR="$GEN" \
         -DSSR_NRO_TITLE="${SSR_NRO_TITLE:-ssrecomp}" \
         -DSSR_SWITCH_ROMFS="${SSR_SWITCH_ROMFS:-}" \
@@ -106,8 +119,9 @@ if [ "$JIT" = 1 ]; then
         -DSSR_JIT=ON
 elif [ ! -f "$BUILD/build.ninja" ]; then
     cmake -S . -B "$BUILD" -G Ninja "${PKGCONF[@]}" \
-        -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/Switch.cmake" \
+        -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/$TC_PATH" \
         -DCMAKE_BUILD_TYPE=Release \
+        -DSSR_SWITCH2="$SWITCH2" \
         -DSSR_GENERATED_DIR="$HERE/gen"
 fi

````

### 2.4 `tools/switch/build_forwarder.sh`

Picks the Switch 2 toolchain path (via `SSR_SWITCH2`) for the forwarder CMake configure and cache check. Note that the `all` build on Switch 2 skips the forwarder entirely (see `build_game.sh` below).

#### Exact diff

````diff
diff --git a/tools/switch/build_forwarder.sh b/tools/switch/build_forwarder.sh
index bc04ab6..bc41081 100755
--- a/tools/switch/build_forwarder.sh
+++ b/tools/switch/build_forwarder.sh
@@ -6,12 +6,14 @@ set -euo pipefail
 HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
 DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
 export DEVKITPRO
+# SSR_SWITCH2=1: Switch 2 toolchain (libounce) instead of Switch 1.
+if [ "${SSR_SWITCH2:-0}" = 1 ]; then TC_PATH="libounce/cmake/Switch2.cmake"; else TC_PATH="cmake/Switch.cmake"; fi
 # (A build folder made with devkitPro in another place, in Docker say, starts again: CMake keeps
 # the compilers it found the first time.)
-if [ -f "$1/CMakeCache.txt" ] && ! grep -q "^CMAKE_TOOLCHAIN_FILE:[A-Z]*=$DEVKITPRO/cmake/Switch.cmake\$" "$1/CMakeCache.txt"; then
+if [ -f "$1/CMakeCache.txt" ] && ! grep -q "^CMAKE_TOOLCHAIN_FILE:[A-Z]*=$DEVKITPRO/$TC_PATH\$" "$1/CMakeCache.txt"; then
     rm -rf "$1/CMakeCache.txt" "$1/CMakeFiles"
 fi
 cmake -S "$HERE/tools/switch/forwarder" -B "$1" -G Ninja -DCMAKE_BUILD_TYPE=Release \
-    -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/Switch.cmake" -DSSR_FORWARDER_OUT="$2" >/dev/null
+    -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/$TC_PATH" -DSSR_FORWARDER_OUT="$2" >/dev/null
 ninja -C "$1" exefs
 ls -l "$2"
````

### 2.5 `tools/switch/build_game.sh`

- Exports `SSR_SWITCH2` defaulting to `0` so child scripts inherit the same selection.
- When `SSR_SWITCH2=1`, requires `libounce/cmake/Switch2.cmake`, `portlibs/switch2/bin/aarch64-none-elf-pkg-config`, and `portlibs/switch/lib/libSDL2.a`; there is no Docker fallback because the upstream `devkitpro/devkita64` image has no Switch 2 support.
- In the `all` build target, Switch 2 skips building the HOME Menu forwarder and deletes any previously generated `romfs/forwarder` directory. The forwarder is a Switch 1 mechanism (`elf2nso` + `.npdm` + Homebrew Menu handoff) with no kaiHEN equivalent yet; the launcher reports a missing loader instead of crashing.
- All other Switch 1 behavior is unchanged when `SSR_SWITCH2` is unset/0.

#### Exact diff

````diff
diff --git a/tools/switch/build_game.sh b/tools/switch/build_game.sh
index e30ed99..9bb64d6 100755
--- a/tools/switch/build_game.sh
+++ b/tools/switch/build_game.sh
@@ -51,6 +51,10 @@ cd "$HERE"
 GAME="${1:-}"
 ROM="${2:-}"
 IMAGE=devkitpro/devkita64
+# SSR_SWITCH2=1: Nintendo Switch 2 (libounce devkit: Switch2.cmake, drako3d/uam2,
+# -lkaihen JIT provider) instead of Switch 1. Exported so the per-game build
+# scripts below inherit it.
+export SSR_SWITCH2="${SSR_SWITCH2:-0}"
 # The decompilation versions the function names come from (only their symbol files are fetched).
 BW2_DECOMP=https://github.com/fuddlesworth/pokebw2.git
 BW2_COMMIT=753b3fd97683fc619bb98b52e7276afac3d5e32f
@@ -83,7 +87,16 @@ done
 # The toolchain: devkitPro installed here, or else its Docker image.
 DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
 DOCKER=""
-if [ -f "$DEVKITPRO/cmake/Switch.cmake" ] && [ -f "$DEVKITPRO/portlibs/switch/lib/libSDL2.a" ]; then
+if [ "$SSR_SWITCH2" = 1 ]; then
+    # Switch 2 needs libounce installed in the devkitPro tree (ouncebrew/ounce-devkit);
+    # devkitPro's Docker image has no Switch 2 support, so there is no fallback here.
+    if [ -f "$DEVKITPRO/libounce/cmake/Switch2.cmake" ] && [ -f "$DEVKITPRO/portlibs/switch2/bin/aarch64-none-elf-pkg-config" ] && [ -f "$DEVKITPRO/portlibs/switch/lib/libSDL2.a" ]; then
+        export DEVKITPRO
+        export PATH="$DEVKITPRO/tools/bin:$PATH"
+    else
+        fail "the Switch 2 devkit (libounce) is not in $DEVKITPRO. Install ouncebrew/ounce-devkit into devkitPro first"
+    fi
+elif [ -f "$DEVKITPRO/cmake/Switch.cmake" ] && [ -f "$DEVKITPRO/portlibs/switch/lib/libSDL2.a" ]; then
     export DEVKITPRO
     export PATH="$DEVKITPRO/tools/bin:$PATH"
 elif command -v docker >/dev/null 2>&1; then
@@ -159,9 +172,16 @@ all)
     cp tools/regions/*.txt "$ROMFS/funcs/"
     python3 tools/regions/package_profiles.py --funcs "$ROMFS/funcs" --portable "$HERE/build-gen-tables/rc_portable.cpp"
     # The HOME Menu entries' program (HOME MENU ICONS in the list's settings: frontend/switch_forwarder.cpp).
-    say "The HOME Menu icons' loader (tools/switch/forwarder)"
-    build bash tools/switch/build_forwarder.sh "$HERE/$BUILD/forwarder-build" "$ROMFS/forwarder"
-    [ -s "$ROMFS/forwarder/main" ] && [ -s "$ROMFS/forwarder/main.npdm" ] || fail "the HOME Menu icons' loader was not made"
+    if [ "$SSR_SWITCH2" = 1 ]; then
+        # The forwarder is a Switch 1 program (elf2nso + npdm); kaiHEN has no equivalent
+        # yet, and the settings action reports the missing loader instead of crashing.
+        say "Switch 2: HOME Menu forwarder skipped"
+        rm -rf "$ROMFS/forwarder"
+    else
+        say "The HOME Menu icons' loader (tools/switch/forwarder)"
+        build bash tools/switch/build_forwarder.sh "$HERE/$BUILD/forwarder-build" "$ROMFS/forwarder"
+        [ -s "$ROMFS/forwarder/main" ] && [ -s "$ROMFS/forwarder/main.npdm" ] || fail "the HOME Menu icons' loader was not made"
+    fi
     # The list's box art built in (SSR_PC_ART: a folder of your own, IREO.jpg ..., as for the PC
     # download), copied beside the build so that the build (in Docker too) can see it.
     ART=""
````

---

## 3. General frontend / platform changes

### 3.1 `frontend/dekoprobe.cpp`

Includes `<drako3d.h>` instead of `<deko3d.h>` under `__SWITCH2__`. This is the small GPU probe program built into the frontend; drako3d preserves the `dk*` C API, so no code changes are needed inside the probe.

#### Exact diff

````diff
diff --git a/frontend/dekoprobe.cpp b/frontend/dekoprobe.cpp
index 4a96650..2c57ed8 100644
--- a/frontend/dekoprobe.cpp
+++ b/frontend/dekoprobe.cpp
@@ -7,7 +7,11 @@
 #include <cstring>
 #include <vector>

+#ifdef __SWITCH2__
+#include <drako3d.h> // deko3d's Switch 2 successor: same C API (dk* names)
+#else
 #include <deko3d.h>
+#endif
 #include <switch.h>

 #include "deko_shaders/probe_vsh.h"
````

### 3.2 `frontend/switch_forwarder.cpp`

libounce's `NacpStruct` exposes the language array as `nacp.lang_data.lang` (a union member under TitlesDataFormat 0), whereas Switch 1 libnx exposes `nacp.lang`. This compile fix is guarded by `__SWITCH2__`. It is compiled so the source remains buildable under libounce, even though the forwarder step is skipped for Switch 2 builds.

#### Exact diff

````diff
diff --git a/frontend/switch_forwarder.cpp b/frontend/switch_forwarder.cpp
index 6a01431..52b59e9 100644
--- a/frontend/switch_forwarder.cpp
+++ b/frontend/switch_forwarder.cpp
@@ -516,7 +516,11 @@ std::string HomeMenuName(const std::string& name)
 void PatchNacp(NacpStruct& nacp, const std::string& name, u64 tid)
 {
     const std::string shown = HomeMenuName(name);
+#ifdef __SWITCH2__
+    for (NacpLanguageEntry& lang : nacp.lang_data.lang) // libounce: lang is a union member (TitlesDataFormat 0)
+#else
     for (NacpLanguageEntry& lang : nacp.lang)
+#endif
     {
         memset(lang.name, 0, sizeof(lang.name));
         strncpy(lang.name, shown.c_str(), sizeof(lang.name) - 1);
````

### 3.3 `frontend/switch_platform.cpp`

In the GBA launch branch, `MoveMainThread()` is called before `GbaRa::Play(...)`. The existing helper (defined later in the same file, line ~2061) moves the calling thread to core 2, matching the DS emulation thread placement so emulation/rendering do not contend with core 0's system/SDL work. The comment states no CPU clock change is made. This placement affects anything that runs on the main thread while the GBA player is active (audio thread/host work, RT achievements, etc.).

#### Exact diff

````diff
diff --git a/frontend/switch_platform.cpp b/frontend/switch_platform.cpp
index cb88c16..3993888 100644
--- a/frontend/switch_platform.cpp
+++ b/frontend/switch_platform.cpp
@@ -1833,6 +1833,9 @@ bool Start(int& argc, char**& argv)
         const std::string cfgAt = SettingsPath(dir);
         CloudAuto::Start(cfgAt.substr(0, cfgAt.find_last_of('/')), Launcher::HubSavePath(game)); // (the save the game reads: its saves folder)
         const u64 gbaStart = armGetSystemTick();
+        // (The GBA player runs on this thread; core 0 also has SDL's audio thread. The DS path
+        // moves its main thread to core 2 for the same reason. No clock change.)
+        MoveMainThread();
         GbaRa::Play(game.rom, o, SettingsPath(dir));
         PlayTime::Add(cfgAt.substr(0, cfgAt.find_last_of('/')), (long long)(armTicksToNs(armGetSystemTick() - gbaStart) / 1000000000ULL));
         CloudAuto::Saved();
````

### 3.4 `frontend/main.cpp`

Two Switch 2 changes:

1. **JIT literal optimizations disabled on Switch 2** in `MakeConsole`: `jit.LiteralOptimizations = false;` inside `#ifdef __SWITCH2__`. This is explicitly marked as a diagnostic from earlier JIT crash isolation (literal optimizations embed guest literal values in compiled blocks). It remains in the tree; it only affects Switch 2 JIT runs of non-recompiled games (Black/White/Black 2/White 2 path), not Switch 1 or recompiled games. The default in `melonDS/src/Args.h` is `true`. Keep or remove deliberately once JIT stability is confirmed.
2. **Wide-GPU GL worker enabled on Switch 2** in the `SSR_GPU3D`/`WideGpu` setup block: the guard changes from `#ifndef __SWITCH__` to `#if !defined(__SWITCH__) || defined(__SWITCH2__)`. On Switch 1 the wide-GPU backend is deko3D so no GL worker is used; on Switch 2 the chosen backend is OpenGL (Zink/NVK), which therefore needs the worker thread and its own EGL context (`WideGpuGLThreaded = !opt.headless`, `WideGpuGLRelease = SsrReleaseGLContext`). This works with the per-thread EGL context changes in `frontend/glcontext.cpp` (Section 5).

#### Exact diff

````diff
diff --git a/frontend/main.cpp b/frontend/main.cpp
index f651829..b6149ae 100644
--- a/frontend/main.cpp
+++ b/frontend/main.cpp
@@ -1141,6 +1141,12 @@ static std::unique_ptr<NDS> MakeConsole(const std::vector<uint8_t>& rom, const s
     {
         JITArgs jit;
         if (getenv("SSR_JIT_NOFASTMEM")) jit.FastMemory = false;
+#ifdef __SWITCH2__
+        // DIAGNOSTIC (Switch 2 JIT crash isolation): literal optimizations embed guest
+        // literal values in compiled blocks; if BW games then run under the JIT, the
+        // fault is in literal invalidation/publishing interaction, not far calls.
+        jit.LiteralOptimizations = false;
+#endif
         args.JIT = jit;
     }
     else args.JIT = std::nullopt;
@@ -2609,9 +2615,10 @@ int main(int argc, char** argv)
         if (want && UseGpu3D) want = false; // (the 3D on the graphics chip draws the wide view itself)
         melonDS::GLThreadRenderer::CreateContext = SsrCreateGLContext;
         melonDS::WideGpuGLGetProc = SsrGLGetProc;
-#ifndef __SWITCH__
+#if !defined(__SWITCH__) || defined(__SWITCH2__)
         // In play its drawing goes on a thread of its own (the headless tests keep everything on
-        // their one thread).
+        // their one thread). On Switch 2 the wide-GPU backend is OpenGL, so it needs the worker
+        // thread (and its own EGL context) just as the PC build does; Switch 1 uses deko3D.
         melonDS::WideGpuGLThreaded = !opt.headless;
         melonDS::WideGpuGLRelease = SsrReleaseGLContext;
 #endif
````

---

## 4. GBA frontend changes (`gba/frontend/main.cpp`)

This file contains the largest set of changes. The important groups are:

- **Direct libnx `audren` audio on Switch 2** replacing SDL audio callback/ring/resampler path. It follows upstream mGBA's Switch frontend (`_postAudioBuffer`) and the GBA-kaiHEN reference: mGBA posts complete 1024-sample native-rate buffers from inside `core->runFrame`; six 1024-sample wave buffers give ~187 ms of headroom. No host resampling, no SDL audio thread, no ring buffer, no SDL audio subsystem on Switch 2.
- **Widescreen startup fix**: load config first, then set `gba.wideExtra`, then call `reloadConfigOption("gba.wideExtra")` before `setVideoBuffer`.
- **VSYNC setting** (`vsync` on/off, default on) with SDL renderer creation/swap-interval and `canLock` changes.
- **Diagnostics and pacing**: `[gba-perf]`, `[gba-realtime]`, renderer/display logs, SDL audio queue-health logs, precise deadline pacing instead of `sleep_for`.
- **SDL audio improvements for non-Switch-2 platforms**: prefill silence on startup/resume, queue feedback run adjustment, queue diagnostics.

### 4.1 Constants, settings, fields

- Adds `#include <malloc.h>` for `memalign` used by the audren pool.
- Defines `AudrenSamples = 1024`, `AudrenBuffers = 6` under `__SWITCH2__`.
- Adds the `vsync` setting to the DISPLAY settings list. `vsync=1` keeps SDL vsync; `vsync=0` disables `SDL_RENDERER_PRESENTVSYNC`, sets swap interval 0, and forces clock pacing (`canLock` false).
- Adds `vsyncWanted` to `App`, initialized true and updated in `OpenWindow` from the setting.
- Adds SDL audio health counters (`audioCalls`, `audioUnder`, `audioOver`, `audioEmpty`, `audioQMin/Max/Sum`) used on non-Switch-2 platforms.
- Adds Switch 2 audren state: static owner pointer `sAudrenApp`, `mAVStream audrenStream`, `AudioDriver audrenDriver`, `AudioDriverWaveBuf audrenWaveBufs[6]`, aligned `audrenPool`, readiness/voice-init/fast-forward flags, counters (`submits`, `waits`, `skips`, `safetyDrops`, `calls`) and `audrenRate`.

### 4.2 Window/renderer setup and display logging

- Reads `vsync` and uses `syncFlag = wantVsync ? SDL_RENDERER_PRESENTVSYNC : 0` when creating the accelerated/fallback renderer.
- Calls `SDL_GL_SetSwapInterval(0)` when vsync is off, `1` when on (the renderer flag alone did not reach EGL on Switch).
- Logs renderer name and output resolution, and display settings (`widescreen`, `scaling`, `vsync`, `hd`, `lcd`, `colour`, `zoom`) to stderr for hardware diagnostics.

### 4.3 Direct audren implementation (Switch 2 only)

Exact methods and behaviors:

- **`AudrenPostAudioBufferThunk`**: C-compatible `mAVStream::postAudioBuffer` callback forwarding to the `App` instance via `sAudrenApp`.
- **`AudrenPostAudioBuffer`**:
  - If not ready/core, clears `mAudioBuffer` (prevents core buffer filling).
  - During fast-forward or muted tap-slow (`audrenFastForward`), increments `skips`, clears buffer and returns (silent fast-forward; no stall).
  - Loops `audrvUpdate`, scans six wave buffers for `Free` or `Done`; if all six busy, increments `waits` and calls `audrenWaitFrame()`, with a safety cap of 50 waits (~250 ms) after which it increments `safetyDrops`, clears the buffer and returns rather than ever freezing emulation. The reference mGBA path blocks only when all buffers are busy; this is the same clock mechanism with a deadlock guard.
  - Copies exactly `AudrenSamples` frames into the chosen pool slice, zero-fills if fewer frames were available, cleans data cache (`armDCacheFlush`) because the audio renderer reads the buffer from another core, enqueues via `audrvVoiceAddWaveBuf`, starts voice if not playing (`audrvVoiceIsPlaying`/`audrvVoiceStart`), calls `audrvUpdate`, increments `submits`.
- **`OpenAudren`**:
  - Calls `SDL_QuitSubSystem(SDL_INIT_AUDIO)` to release SDL audio so libnx owns audren.
  - Configures `AudioRendererConfig`: 48 kHz output, 24 voices, 0 effects, 1 sink, 1 mix object, 2 mix buffers.
  - Calls `audrenInitialize`, `audrvCreate(&driver, &config, 2)` (2 final mix channels); reports failures.
  - Allocates `1024 * 6 * 2 * sizeof(int16_t)` bytes with `memalign(AUDREN_MEMPOOL_ALIGNMENT, ...)`, adds/attaches mempool, adds default device sink `MainAudioOut` with two channels `{0,1}`, `audrvUpdate`, `audrenStartAudioRenderer`.
  - Initializes six `AudioDriverWaveBuf` entries all pointing at the pool base (`data_raw = audrenPool`, `size = whole pool bytes`) with `start_sample_offset = 1024*i`, `end_sample_offset = 1024*(i+1)`, matching the reference's wave-buffer layout.
  - Initializes `audrenStream.postAudioBuffer = AudrenPostAudioBufferThunk`, marks ready, logs `[gba] sound: audren 48000 Hz, 6 x 1024 samples`.
- **`CloseAudren`**: stops voice/update, closes driver, exits audren, frees pool, resets flags.
- **`AudrenStartGame`**:
  - Stops previous voice if initialized; resets local wavebuf states (`Free`, non-looping, null next, sequence 0).
  - Computes `ratio = mCoreCalculateFramerateRatio(core, Fps)`, `sampleRate = core->audioSampleRate(core)` (GBA native 32768 Hz), `audrenRate = sampleRate / ratio` (~32917 Hz), so playback rate matches the game running at 60 fps vs GBA's 59.73 Hz (the same pitch/rate scaling used by the reference).
  - `audrvVoiceInit(&driver, 0, 2, PcmFormat_Int16, (int)audrenRate)`, destination final mix, identity stereo mix factors, voice volume 1.0, `audrvUpdate`.
  - Resets counters, attaches `audrenStream` via `core->setAVStream(core, &audrenStream)`, logs `[gba] audren voice ... Hz (game ... Hz)`.
- **`AudrenStopGame`**: clears `sAudrenApp`, detaches stream from core (`setAVStream(core, nullptr)`), stops voice/updates, clears fast-forward flag.

### 4.4 Audio open/prefill/sound paths

- **`OpenAudio()`**: Switch 2 calls `OpenAudren()` and still initializes `audioOut`/`audioTmp` (shared allocs harmless); all other platforms keep the SDL device path (comment text updated to "Switch 1"). SDL sample buffer 2048 on Switch 1, 512 elsewhere.
- **`PrefillAudio()`**: new helper for SDL platforms: queues silence sized to the target queue room before starting/resuming so SDL playback does not underrun at startup. On Switch 2 it returns immediately (audren is driven by core `postAudioBuffer`).
- **`Sound()`**:
  - Switch 2 branch: if not ready clears core buffer; otherwise increments `audrenCalls` and every 60 game frames logs `[gba-audio] audren submits= waits= skips= safety= busy=x/6` by counting non-Free/non-Done wave buffers. It does not resample, does not touch SDL, and does not clear the core audio buffer (postAudioBuffer already consumes complete 1024-sample chunks during `core->runFrame`).
  - Non-Switch 2 branch: unchanged resampling/queueing behavior plus new diagnostics: captures `queuedBefore`, checks `queuedBefore < room`, then samples `queuedAfter`; increments underrun/overflow/empty counters; logs `[gba-audio] q min..max avg target device n nudge under over empty` every 60 calls.

### 4.5 Start/Stop/Close/RunFrame/Resume lifecycle

- **`Start()`**:
  - Fixed widescreen ordering: `mCoreLoadConfig(core)` now runs **before** setting `gba.wideExtra`; after setting it calls `core->reloadConfigOption(core, "gba.wideExtra", nullptr)` before `core->setVideoBuffer`. Previously `mCoreLoadConfig` after setting `wideExtra` wiped the value, causing startup widescreen bugs.
  - Sets core audio buffer size to `AudrenSamples` (1024) on Switch 2 instead of 4096, matching one audren wave buffer.
  - At end: Switch 2 calls `AudrenStartGame(); PrefillAudio();`; other platforms clear SDL queue, prefill, and unpause SDL audio.
- **`Stop()`**: on Switch 2 calls `AudrenStopGame()` before resampler deinit/core deinit.
- **`Close()`**: on Switch 2 calls `CloseAudren()` after SDL audio cleanup.
- **`RunFrame()`**: before `core->runFrame(core)`, Switch 2 sets `audrenFastForward = ff || (tapSlow && set.Get("ff_mute") == "1")`, so the mGBA audio callback skips audio during fast-forward/muted tap-slow instead of trying to enqueue it.
- **Pause menu / Resume**: `OpenPause` already paused SDL audio if present. `Resume()` now clears SDL queued audio and calls `PrefillAudio()` before `SDL_PauseAudioDevice(audio, 0)` for SDL platforms. On Switch 2 `audio == 0` so the SDL path is skipped; audren continues playing whatever wave buffers were already queued until they drain. (There is no explicit audren pause/stop in `OpenPause`/`Resume`.)

### 4.6 Settings page, VSYNC behavior, timing, logs, SDL init

- Adds `"vsync"` to the DISPLAY settings array so the setting is shown on the GBA settings page.
- `canLock = realTime && vsyncWanted && !getenv("GBAW_TEST_CLOCK")` means turning VSYNC off forces clock pacing even if presents look regular.
- Main loop now has:
  - `[gba-perf]` every 300 pictures: `pictures`, `game frames`, average `run/draw/present/loop ms`, max values, `lock`, `per` — used to tell emulation cost from present/vsync judder.
  - SDL audio-queue feedback run adjustment under `if (audio && !FastForward() && realTime)`: if SDL queue < 75% target run an extra GBA frame; if >125% skip one. Because Switch 2 sets `audio = 0` in audren mode, this branch is inactive on Switch 2; audren uses blocking only when all six wave buffers are busy.
  - precise clock pacing when not locked to vsync: instead of `sleep_for(wait)`, computes an absolute deadline and sleeps until ~1 ms before it, then yields until the deadline (because `sleep_for` overshoots on Switch and caused uneven 1/60 s audio feeding). Falls back to `SDL_Delay(1)` if spent <2 ms.
  - `[gba-realtime]` report now emitted in any real-time play session (not only tests), goes to stderr (was stdout), and waits until not paused.
- `InitSdl()` on Switch 2 initializes only `SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER`; no `SDL_INIT_AUDIO` (audren is direct). Other platforms still initialize audio.

### 4.7 Untracked backup snapshots (not compiled)

`gba/frontend/main-audio4-queue-backup.cpp` (7233 lines, SHA256 `cf1a02deb059949fd657497a35c7593942d451021e761303f7f02e46985ff02e`), `main-audio5-ring-backup.cpp` (7380 lines, SHA256 `7454a86de50ffc44f3085c3575183fe412463d6951e7b7237219dae93d7e7520`), and `main-callback-backup.cpp` (7347 lines, SHA256 `0a6469841bbed2cfcff41ca203d3fdc0f676b5494d84a38ede7977224bb63e03`) were local snapshots of prior audio experiments in the original development working tree. `gba/CMakeLists.txt` compiles only `frontend/main.cpp`; these backup files are not part of the build or diff to upstream and are intentionally excluded from the publish clone and should not be deployed or committed.

### 4.8 Exact diff for `gba/frontend/main.cpp`

````diff
diff --git a/gba/frontend/main.cpp b/gba/frontend/main.cpp
index 618a713..fc1b103 100755
--- a/gba/frontend/main.cpp
+++ b/gba/frontend/main.cpp
@@ -81,6 +81,7 @@ extern "C" int pk_wide_take_fail;   // pk_wide.c, test log only
 #include "pokedaisy/wide_camera.h"
 #if defined(__SWITCH__)
 #include <switch.h>
+#include <malloc.h>
 #endif

 #include "android.h"
@@ -119,6 +120,13 @@ constexpr int GbaW = 240, GbaH = 160;
 constexpr int MaxExtra = 112;                 // the most the game patches support a side
 constexpr int MaxW = GbaW + 2 * MaxExtra;     // 464
 constexpr double Fps = 60.0;                  // the GBA's 59.73 is run at the screen's 60
+#if defined(__SWITCH2__)
+// Direct audren path, the same design as mGBA's Switch frontend (and GBA-kaiHEN):
+// mGBA's postAudioBuffer callback hands complete 1024-sample native-rate buffers to
+// audren; six wave buffers give about 187 ms of headroom.
+constexpr size_t AudrenSamples = 1024;
+constexpr int AudrenBuffers = 6;
+#endif

 // GBA keys, as mGBA numbers them.
 enum GbaKey { K_A, K_B, K_SELECT, K_START, K_RIGHT, K_LEFT, K_UP, K_DOWN, K_R, K_L };
@@ -181,6 +189,9 @@ const std::vector<Setting>& SettingsList()
           "HOW THE GBA'S SMALL PICTURE IS ENLARGED TO YOUR SCREEN. SHARP: CRISP SQUARE PIXELS THAT FILL THE SCREEN. "
           "SMOOTH: THE PIXELS' EDGES SOFTENED. PIXEL PERFECT: ONLY WHOLE-NUMBER ZOOMS (4X, 5X, NEVER 4.5X), SO EVERY "
           "PIXEL IS EXACTLY THE SAME SIZE, WITH A THIN BLACK BORDER." },
+        { "vsync", "VSYNC", onOff, "1",
+          "ON: EACH PICTURE WAITS FOR THE SCREEN'S REFRESH. OFF: THE PICTURE IS SHOWN AS SOON AS IT IS MADE AND THE "
+          "GAME IS PACED BY THE CLOCK; TRY IT IF VSYNC CAUSES STUTTER." },
         { "hd_filter", "HD FILTER", onOff, "0",
           "ON: THE PIXEL ART IS REDRAWN WITH SMOOTH EDGES AND CURVES (XBRZ). OFF: THE GAME'S OWN PIXELS." },
         { "lcd", "LCD EFFECT", onOff, "0", "ON: A FAINT GRID BETWEEN THE PIXELS, LIKE A GBA'S OWN SCREEN." },
@@ -692,6 +703,7 @@ struct App
     bool embedded = false;
     std::string listCache;   // what each ROM is (Games::Scan): saves/rom-list.txt
     bool realTime = true;  // paced and drawn as for play (tests: only with GBAW_TEST_REALTIME)
+    bool vsyncWanted = true; // the VSYNC setting; false: clock pacing, never lock to measured presents
     int maxTex = 8192;
     unsigned long long gameFrames = 0;
     bool shotTaken = false;
@@ -922,6 +934,25 @@ struct App
     struct mAudioResampler resampler{};
     struct mAudioBuffer audioOut{};
     std::vector<int16_t> audioTmp;
+    // Audio queue health, logged every 60 frames: bytes queued, target, underruns,
+    // overflows and frames where the resampler produced no samples.
+    unsigned long long audioCalls = 0, audioUnder = 0, audioOver = 0, audioEmpty = 0;
+    double audioQMin = 1e9, audioQMax = 0, audioQSum = 0;
+#if defined(__SWITCH2__)
+    // Direct audren output: mGBA posts complete native-rate buffers from inside
+    // core->runFrame; six audren wave buffers carry them to the audio renderer.
+    static inline App* sAudrenApp = nullptr;
+    struct mAVStream audrenStream{};
+    AudioDriver audrenDriver{};
+    AudioDriverWaveBuf audrenWaveBufs[AudrenBuffers]{};
+    int16_t* audrenPool = nullptr;
+    bool audrenReady = false;
+    bool audrenVoiceInit = false;
+    bool audrenFastForward = false;
+    unsigned long long audrenSubmits = 0, audrenWaits = 0, audrenSkips = 0;
+    unsigned long long audrenSafetyDrops = 0, audrenCalls = 0;
+    double audrenRate = 0;
+#endif

     // Input
     Pads pads;
@@ -1041,14 +1072,19 @@ struct App
             SDL_FreeSurface(icon);
         }
 #endif
+        const bool wantVsync = set.Get("vsync") != "0";
+        vsyncWanted = wantVsync;
         if (!realTime)
             // (Tests draw in software, unless GBAW_TEST_GPU asks for the graphics card's path.)
             ren = SDL_CreateRenderer(win, -1, (getenv("GBAW_TEST_GPU") ? SDL_RENDERER_ACCELERATED : SDL_RENDERER_SOFTWARE) | SDL_RENDERER_TARGETTEXTURE);
         else
         {
-            ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_TARGETTEXTURE);
-            if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_TARGETTEXTURE);
+            const Uint32 syncFlag = wantVsync ? SDL_RENDERER_PRESENTVSYNC : 0;
+            ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | syncFlag | SDL_RENDERER_TARGETTEXTURE);
+            if (!ren) ren = SDL_CreateRenderer(win, -1, syncFlag | SDL_RENDERER_TARGETTEXTURE);
             if (!ren) ren = SDL_CreateRenderer(win, -1, 0);
+            if (ren && !wantVsync) SDL_GL_SetSwapInterval(0);
+            else if (ren) SDL_GL_SetSwapInterval(1); // (the renderer flag alone did not reach EGL)
 #if defined(__linux__) && !defined(__ANDROID__)
             // Linux on a screen at 120, 180 or 240 Hz (a Steam Deck docked at 120, #173): the driver
             // holds each picture for 2, 3 or 4 refreshes, so they come back 60 a second and Run()
@@ -1068,8 +1104,19 @@ struct App
         }
         if (!ren) return false;
         SDL_RendererInfo info;
-        if (!SDL_GetRendererInfo(ren, &info) && info.max_texture_width > 0)
+        const bool infoOk = !SDL_GetRendererInfo(ren, &info);
+        if (infoOk && info.max_texture_width > 0)
             maxTex = std::min(info.max_texture_width, info.max_texture_height);
+        {
+            int ow = 0, oh = 0;
+            SDL_GetRendererOutputSize(ren, &ow, &oh);
+            fprintf(stderr, "[gba] renderer: %s, output %dx%d\n",
+                    infoOk && info.name ? info.name : "?", ow, oh);
+            fprintf(stderr, "[gba] display: widescreen=%s scaling=%s vsync=%d hd=%d lcd=%d colour=%d zoom=%d\n",
+                    set.Get("widescreen").c_str(), set.Get("scaling").c_str(), (int)wantVsync,
+                    set.Get("hd_filter") == "1", set.Get("lcd") == "1", set.Get("colour") == "1",
+                    set.Get("zoom") == "1");
+        }
         gameTex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING, MaxW, GbaH);
         if (!gameTex) return false;
         SDL_SetTextureScaleMode(gameTex, SDL_ScaleModeNearest);
@@ -1094,14 +1141,208 @@ struct App
     // frames queued it ran dry between them, and anything over ten frames was thrown away,
     // both heard as crackling).

+#if defined(__SWITCH2__)
+    static void AudrenPostAudioBufferThunk(struct mAVStream*, struct mAudioBuffer* buffer)
+    {
+        if (sAudrenApp) sAudrenApp->AudrenPostAudioBuffer(buffer);
+    }
+
+    // Called by mGBA from inside core->runFrame whenever a complete 1024-sample
+    // native-rate buffer is ready. Submit it straight to audren, waiting for a
+    // wave buffer only when all six are busy (the reference mGBA Switch path).
+    void AudrenPostAudioBuffer(struct mAudioBuffer* buffer)
+    {
+        if (!audrenReady || !core)
+        {
+            mAudioBufferClear(buffer);
+            return;
+        }
+        if (audrenFastForward)
+        {
+            audrenSkips++;
+            mAudioBufferClear(buffer);
+            return;
+        }
+        int i;
+        int waited = 0;
+        for (;;)
+        {
+            audrvUpdate(&audrenDriver);
+            for (i = 0; i < AudrenBuffers; ++i)
+            {
+                if (audrenWaveBufs[i].state == AudioDriverWaveBufState_Free ||
+                    audrenWaveBufs[i].state == AudioDriverWaveBufState_Done)
+                    break;
+            }
+            if (i < AudrenBuffers) break;
+            if (waited >= 50)
+            {
+                // (~250 ms: six full buffers should free one within ~31 ms. Never
+                // let a stuck voice freeze the emulator.)
+                audrenSafetyDrops++;
+                mAudioBufferClear(buffer);
+                return;
+            }
+            audrenWaits++;
+            audrenWaitFrame();
+            waited++;
+        }
+        int16_t* dest = audrenPool + (size_t)i * AudrenSamples * 2;
+        const size_t got = mAudioBufferRead(buffer, dest, AudrenSamples);
+        if (got < AudrenSamples)
+            memset(dest + got * 2, 0, (AudrenSamples - got) * 2 * sizeof(int16_t));
+        armDCacheFlush(dest, AudrenSamples * 2 * sizeof(int16_t));
+        audrvVoiceAddWaveBuf(&audrenDriver, 0, &audrenWaveBufs[i]);
+        if (!audrvVoiceIsPlaying(&audrenDriver, 0))
+            audrvVoiceStart(&audrenDriver, 0);
+        audrvUpdate(&audrenDriver);
+        audrenSubmits++;
+    }
+
+    void OpenAudren()
+    {
+        // (No SDL audio device on Switch 2: SDL's audio subsystem is released so
+        // libnx audren owns the audio renderer.)
+        SDL_QuitSubSystem(SDL_INIT_AUDIO);
+        AudioRendererConfig config{};
+        config.output_rate = AudioRendererOutputRate_48kHz;
+        config.num_voices = 24;
+        config.num_effects = 0;
+        config.num_sinks = 1;
+        config.num_mix_objs = 1;
+        config.num_mix_buffers = 2;
+        Result rc = audrenInitialize(&config);
+        if (R_FAILED(rc))
+        {
+            fprintf(stderr, "[gba] audrenInitialize failed: 0x%x\n", (unsigned)rc);
+            return;
+        }
+        rc = audrvCreate(&audrenDriver, &config, 2);
+        if (R_FAILED(rc))
+        {
+            fprintf(stderr, "[gba] audrvCreate failed: 0x%x\n", (unsigned)rc);
+            audrenExit();
+            return;
+        }
+        const size_t bytes = AudrenSamples * AudrenBuffers * 2 * sizeof(int16_t);
+        audrenPool = (int16_t*)memalign(AUDREN_MEMPOOL_ALIGNMENT, bytes);
+        if (!audrenPool)
+        {
+            fprintf(stderr, "[gba] audren buffer allocation failed\n");
+            audrvClose(&audrenDriver);
+            audrenExit();
+            return;
+        }
+        memset(audrenPool, 0, bytes);
+        const int mempool = audrvMemPoolAdd(&audrenDriver, audrenPool, bytes);
+        audrvMemPoolAttach(&audrenDriver, mempool);
+        const u8 channels[] = { 0, 1 };
+        audrvDeviceSinkAdd(&audrenDriver, AUDREN_DEFAULT_DEVICE_NAME, 2, channels);
+        audrvUpdate(&audrenDriver);
+        rc = audrenStartAudioRenderer();
+        if (R_FAILED(rc))
+        {
+            fprintf(stderr, "[gba] audrenStartAudioRenderer failed: 0x%x\n", (unsigned)rc);
+            free(audrenPool);
+            audrenPool = nullptr;
+            audrvClose(&audrenDriver);
+            audrenExit();
+            return;
+        }
+        for (int i = 0; i < AudrenBuffers; i++)
+        {
+            audrenWaveBufs[i] = {};
+            audrenWaveBufs[i].data_raw = audrenPool;
+            audrenWaveBufs[i].size = bytes;
+            audrenWaveBufs[i].start_sample_offset = (s32)(AudrenSamples * i);
+            audrenWaveBufs[i].end_sample_offset = (s32)(AudrenSamples * (i + 1));
+        }
+        audrenStream = {};
+        audrenStream.postAudioBuffer = AudrenPostAudioBufferThunk;
+        audrenReady = true;
+        fprintf(stderr, "[gba] sound: audren 48000 Hz, %d x %zu samples\n", AudrenBuffers, AudrenSamples);
+        fflush(stderr);
+    }
+
+    void CloseAudren()
+    {
+        if (!audrenReady) return;
+        sAudrenApp = nullptr;
+        audrvVoiceStop(&audrenDriver, 0);
+        audrvUpdate(&audrenDriver);
+        audrvClose(&audrenDriver);
+        audrenExit();
+        free(audrenPool);
+        audrenPool = nullptr;
+        audrenReady = false;
+        audrenVoiceInit = false;
+    }
+
+    void AudrenStartGame()
+    {
+        if (!audrenReady || !core) return;
+        sAudrenApp = nullptr;
+        if (audrenVoiceInit)
+        {
+            audrvVoiceStop(&audrenDriver, 0);
+            audrvUpdate(&audrenDriver);
+        }
+        for (int i = 0; i < AudrenBuffers; i++)
+        {
+            audrenWaveBufs[i].state = AudioDriverWaveBufState_Free;
+            audrenWaveBufs[i].is_looping = false;
+            audrenWaveBufs[i].next = nullptr;
+            audrenWaveBufs[i].sequence_id = 0;
+        }
+        const double ratio = mCoreCalculateFramerateRatio(core, Fps);
+        const unsigned sampleRate = core->audioSampleRate(core);
+        audrenRate = sampleRate / ratio;
+        audrvVoiceInit(&audrenDriver, 0, 2, PcmFormat_Int16, (int)audrenRate);
+        audrvVoiceSetDestinationMix(&audrenDriver, 0, AUDREN_FINAL_MIX_ID);
+        audrvVoiceSetMixFactor(&audrenDriver, 0, 1.0f, 0, 0);
+        audrvVoiceSetMixFactor(&audrenDriver, 0, 0.0f, 0, 1);
+        audrvVoiceSetMixFactor(&audrenDriver, 0, 0.0f, 1, 0);
+        audrvVoiceSetMixFactor(&audrenDriver, 0, 1.0f, 1, 1);
+        audrvVoiceSetVolume(&audrenDriver, 0, 1.0f);
+        audrvUpdate(&audrenDriver);
+        audrenVoiceInit = true;
+        audrenSubmits = audrenWaits = audrenSkips = 0;
+        audrenSafetyDrops = audrenCalls = 0;
+        audrenFastForward = false;
+        audrenStream = {};
+        audrenStream.postAudioBuffer = AudrenPostAudioBufferThunk;
+        sAudrenApp = this;
+        core->setAVStream(core, &audrenStream);
+        fprintf(stderr, "[gba] audren voice %.0f Hz (game %u Hz)\n", audrenRate, sampleRate);
+        fflush(stderr);
+    }
+
+    void AudrenStopGame()
+    {
+        sAudrenApp = nullptr;
+        if (core) core->setAVStream(core, nullptr);
+        if (audrenReady && audrenVoiceInit)
+        {
+            audrvVoiceStop(&audrenDriver, 0);
+            audrvUpdate(&audrenDriver);
+        }
+        audrenFastForward = false;
+    }
+#endif
+
     void OpenAudio()
     {
+#if defined(__SWITCH2__)
+        OpenAudren();
+        mAudioBufferInit(&audioOut, 16384, 2);
+        audioTmp.resize(16384 * 2);
+#else
         SDL_AudioSpec want{};
         want.freq = 48000;
         want.format = AUDIO_S16SYS;
         want.channels = 2;
 #if defined(__SWITCH__)
-        // (The Switch: with 512-sample buffers its sound thread ran dry between them and played
+        // (The Switch 1: with 512-sample buffers its sound thread ran dry between them and played
         // about 41,000 samples a second instead of 48,000, so sound piled up and was thrown away:
         // crackly and sped up. The DS games use 1024.)
         want.samples = 2048;
@@ -1117,6 +1358,27 @@ struct App
         fprintf(stderr, "[gba] sound: %d Hz, %d samples a buffer\n", have.freq, (int)have.samples);
         mAudioBufferInit(&audioOut, 16384, 2);
         audioTmp.resize(16384 * 2);
+#endif
+    }
+
+    // Fill the device queue with silence, so it does not start (or resume)
+    // with an empty queue and underrun while the game supplies its first frames.
+    // This fills the same 200 ms room the queue is allowed to use, not just the
+    // steady-state target: the first seconds of a game are heavier than play.
+    void PrefillAudio()
+    {
+#if defined(__SWITCH2__)
+        return; // (audren is driven by core->postAudioBuffer; no queue prefill)
+#else
+        if (!audio) return;
+        const double frameBytes = have.freq / Fps * 4;
+        const double target = std::max(frameBytes * 4, have.samples * 4.0 * 2);
+        const double room = std::max(frameBytes * 10, target * 3);
+        const size_t frames = (size_t)(room / 4);
+        std::vector<int16_t> silence(frames * 2, 0);
+        SDL_QueueAudio(audio, silence.data(), (Uint32)(silence.size() * 2));
+        fprintf(stderr, "[gba] sound prefill: %zu bytes\n", silence.size() * 2);
+#endif
     }

     bool ffWas = false;
@@ -1128,6 +1390,30 @@ struct App
     uint32_t ffKey = 0, ffKeyAt = 0;
     void Sound(bool queue, bool ff = false)
     {
+#if defined(__SWITCH2__)
+        if (!core) return;
+        if (!audrenReady)
+        {
+            mAudioBufferClear(core->getAudioBuffer(core));
+            return;
+        }
+        (void)queue;
+        (void)ff;
+        audrenCalls++;
+        if (audrenCalls % 60 == 0)
+        {
+            int busy = 0;
+            for (int i = 0; i < AudrenBuffers; i++)
+            {
+                const AudioDriverWaveBufState st = audrenWaveBufs[i].state;
+                if (st != AudioDriverWaveBufState_Free && st != AudioDriverWaveBufState_Done)
+                    busy++;
+            }
+            fprintf(stderr, "[gba-audio] audren submits=%llu waits=%llu skips=%llu safety=%llu busy=%d/%d\n",
+                    audrenSubmits, audrenWaits, audrenSkips, audrenSafetyDrops, busy, AudrenBuffers);
+            fflush(stderr);
+        }
+#else
         if (!core) return;
         struct mAudioBuffer* buf = core->getAudioBuffer(core);
         if (!audio)
@@ -1185,13 +1471,33 @@ struct App
             n = queue ? (size_t)ffAudio.PullFrames(audioTmp.data(), std::min(want, (int)(audioTmp.size() / 2)), have.freq) : 0;
         }
         const double room = std::max(frameBytes * 10, target * 3);
-        if (queue && n && queued < room)
+        const double queuedBefore = SDL_GetQueuedAudioSize(audio);
+        if (queue && n && queuedBefore < room)
         {
             SDL_QueueAudio(audio, audioTmp.data(), (Uint32)(n * 4));
             // (Tests: GBAW_AUDIO_DUMP=file, everything sent to the device, raw 16-bit stereo.)
             static FILE* dump = getenv("GBAW_AUDIO_DUMP") ? fopen(getenv("GBAW_AUDIO_DUMP"), "wb") : nullptr;
             if (dump) fwrite(audioTmp.data(), 4, n, dump);
         }
+        const double queuedAfter = SDL_GetQueuedAudioSize(audio);
+        audioCalls++;
+        audioQSum += queuedAfter;
+        audioQMin = std::min(audioQMin, queuedAfter);
+        audioQMax = std::max(audioQMax, queuedAfter);
+        if (queuedBefore < deviceBytes) audioUnder++;
+        if (queuedBefore > room) audioOver++;
+        if (n == 0) audioEmpty++;
+        if (audioCalls % 60 == 0)
+        {
+            fprintf(stderr, "[gba-audio] q %.0f..%.0f avg %.0f target %.0f device %.0f n=%zu nudge=%.4f under=%llu over=%llu empty=%llu\n",
+                    audioQMin, audioQMax, audioQSum / 60.0, target, deviceBytes, n, nudge,
+                    audioUnder, audioOver, audioEmpty);
+            fflush(stderr);
+            audioQMin = 1e9;
+            audioQMax = 0;
+            audioQSum = 0;
+        }
+#endif
     }

     // -----------------------------------------------------------------------------------------
@@ -1233,11 +1539,19 @@ struct App
         opts.audioBuffers = 4096;
         mCoreConfigLoadDefaults(&core->config, &opts);
         mCoreConfigSetDefaultValue(&core->config, "idleOptimization", "detect");
+        mCoreLoadConfig(core);
+        // mCoreLoadConfig reads config.ini and clears the config table, wiping a value set before
+        // it. Set the wide width after the load, then apply it before the video buffer is made.
         wideExtra = WantedExtra();
         mCoreConfigSetIntValue(&core->config, "gba.wideExtra", wideExtra);
-        mCoreLoadConfig(core);
+        core->reloadConfigOption(core, "gba.wideExtra", nullptr);
         core->setVideoBuffer(core, video.data(), MaxW);
+#if defined(__SWITCH2__)
+        // (One audren wave buffer is exactly AudrenSamples; postAudioBuffer fills each one.)
+        core->setAudioBufferSize(core, AudrenSamples);
+#else
         core->setAudioBufferSize(core, 4096);
+#endif
         struct VFile* vf = VFileMemChunk(rom.data(), rom.size());
         if (!vf || !core->loadROM(core, vf))
         {
@@ -1336,11 +1650,17 @@ struct App
         fastToggle = set.Get("fast_lock") == "1";
         holdKeys = true;
         mAudioResamplerInit(&resampler, mINTERPOLATOR_SINC);
+#if defined(__SWITCH2__)
+        AudrenStartGame();
+        PrefillAudio();
+#else
         if (audio)
         {
             SDL_ClearQueuedAudio(audio);
+            PrefillAudio();
             SDL_PauseAudioDevice(audio, 0);
         }
+#endif
         if (g.patch.empty()) Toast("NO WIDESCREEN FOR THIS ROM: " + g.why, 4000);
         else if (g.forced && !ownShape) Toast("ROM HACK: GLITCHY SIDES? TRY ASPECT RATIO 3:2", 6000);
 #ifdef GBAW_EMBEDDED
@@ -1374,6 +1694,9 @@ struct App
             SDL_PauseAudioDevice(audio, 1);
             SDL_ClearQueuedAudio(audio);
         }
+#if defined(__SWITCH2__)
+        AudrenStopGame();
+#endif
         mAudioResamplerDeinit(&resampler);
         ffMusic.Stop();
         fly.Forget();
@@ -1443,6 +1766,9 @@ struct App
         win = nullptr;
         if (audio) SDL_CloseAudioDevice(audio);
         audio = 0;
+#if defined(__SWITCH2__)
+        CloseAudren();
+#endif
         pads.CloseAll();
     }

@@ -1788,6 +2114,9 @@ struct App
         if (!paused) ShinyAlertFrame();
         if (!paused) ItemPopupFrame();
         if (!paused) LevelCapFrame();
+#if defined(__SWITCH2__)
+        audrenFastForward = ff || (tapSlow && set.Get("ff_mute") == "1");
+#endif
         core->runFrame(core);
         fly.FrameEnded();
         if (!paused) { FlyFrame(); TmFrame(); }
@@ -2025,7 +2354,7 @@ struct App
 #endif
         if (IsSettingsPage())
         {
-            static const char* const display[] = { "widescreen", "fullscreen", "scaling", "hd_filter", "lcd", "colour", "zoom", "zoom_text", "day_night", "follower", "nav_style", "repel_prompt", "show_fps" };
+            static const char* const display[] = { "widescreen", "fullscreen", "scaling", "vsync", "hd_filter", "lcd", "colour", "zoom", "zoom_text", "day_night", "follower", "nav_style", "repel_prompt", "show_fps" };
             static const char* const sound[] = { "volume", "ff_mute" };
             static const char* const controls[] = { "gba_start", "buttons", "fast_lock", "ff_speed", "fast_button", "auto_state", "auto_resume" };
             static const char* const gameplay[] = { "instant_text", "reusable_tms", "no_hms", "exp_share", "shiny_alert", "item_popups", "move_advice", "egg_preview", "level_cap", "run_indoors", "wild_encounters", "shiny_odds", "battle_speed", "text_speed", "bike_speed", "surf_speed", "fly_on", "flight_clouds" };
@@ -2166,7 +2495,12 @@ struct App
 #endif
         paused = false;
         holdKeys = true;
-        if (audio) SDL_PauseAudioDevice(audio, 0);
+        if (audio)
+        {
+            SDL_ClearQueuedAudio(audio);
+            PrefillAudio();
+            SDL_PauseAudioDevice(audio, 0);
+        }
     }

 #ifdef GBAW_EMBEDDED
@@ -6652,7 +6986,7 @@ struct App
         SDL_DisplayMode mode;
         if (!SDL_GetWindowDisplayMode(win, &mode)) refresh = mode.refresh_rate;
         int perFrame = 1; // pictures for each GBA frame
-        const bool canLock = realTime && !getenv("GBAW_TEST_CLOCK");
+        const bool canLock = realTime && vsyncWanted && !getenv("GBAW_TEST_CLOCK");
         bool lockToVsync = false;
         PresentClock presentClock;
         int vsyncCount = 0, lastEven = 0;
@@ -6670,6 +7004,12 @@ struct App
         unsigned long long playFrames0 = 0, playFrames1 = 0;
         int pictures = 0, gaps = 0, spaced = 0, uneven = 0;
         double longest = 0;
+        // Where a play frame's time goes, logged every 300 frames: emulation (RunFrame),
+        // Draw (texture upload + copy) and SDL_RenderPresent (vsync). On the Switch this
+        // shows whether judder is the emulator or the presenter.
+        Uint64 perfFrames = 0, perfGameFrames = 0;
+        Uint64 perfRunTicks = 0, perfDrawTicks = 0, perfPresTicks = 0;
+        double perfRunMax = 0, perfDrawMax = 0, perfPresMax = 0, perfLoopMax = 0;
         while (!quit)
         {
             if (testMode) Script();
@@ -6708,6 +7048,7 @@ struct App
             const double dt = (double)(now - last) / freq;
             last = now;
             const unsigned long long framesBefore = gameFrames;
+            const Uint64 tRun0 = SDL_GetPerformanceCounter();
             if (core && screen == PLAY && !paused)
             {
                 int run = 1;
@@ -6725,6 +7066,17 @@ struct App
                         due = 0;
                     }
                 }
+                if (audio && !FastForward() && realTime)
+                {
+                    // Audio-queue feedback: the device consumes 48 kHz; if the queue is low, run
+                    // an extra GBA frame to produce samples, and if it is high, skip one so the
+                    // device catches up. This makes the game speed follow audio, not video.
+                    const double frameBytes = have.freq / Fps * 4;
+                    const double target = std::max(frameBytes * 4, have.samples * 4.0 * 2);
+                    const double q = SDL_GetQueuedAudioSize(audio);
+                    if (q < target * 0.75) run = std::min(4, run + 1);
+                    else if (q > target * 1.25) run = std::max(0, run - 1);
+                }
                 int speed = FastForward() ? std::max(2, set.Int("ff_speed")) : SceneSpeed();
                 {
                     const uint32_t dirMask = (1u << K_UP) | (1u << K_DOWN) | (1u << K_LEFT) | (1u << K_RIGHT);
@@ -6747,6 +7099,7 @@ struct App
             }
             else
                 due = 0;
+            const Uint64 tRun1 = SDL_GetPerformanceCounter();
 #ifdef GBAW_EMBEDDED
             if (raReady && ra && ra->pump) ra->pump(ra->ud, paused || screen != PLAY);
             if (autoStateTimer.Due(SDL_GetTicks(), core && screen == PLAY && !autoStateBlocked && set.Get("auto_state") == "1", paused)) SaveAutomatic();
@@ -6757,12 +7110,48 @@ struct App
             }
 #endif
             Draw();
+            const Uint64 tDraw1 = SDL_GetPerformanceCounter();
 #ifdef GBAW_EMBEDDED
             SecondFrame();
 #endif
             if (testMode) ScriptShots();
             const Uint64 beforePresent = SDL_GetPerformanceCounter();
             SDL_RenderPresent(ren);
+            const Uint64 tPres1 = SDL_GetPerformanceCounter();
+            if (core && screen == PLAY && !paused)
+            {
+                const double runMs = (double)(tRun1 - tRun0) * 1000.0 / freq;
+                const double drawMs = (double)(tDraw1 - tRun1) * 1000.0 / freq;
+                const double presMs = (double)(tPres1 - tDraw1) * 1000.0 / freq;
+                const double loopMs = (double)(tPres1 - tRun0) * 1000.0 / freq;
+                perfFrames++;
+                perfGameFrames += gameFrames - framesBefore;
+                perfRunTicks += tRun1 - tRun0;
+                perfDrawTicks += tDraw1 - tRun1;
+                perfPresTicks += tPres1 - tDraw1;
+                perfRunMax = std::max(perfRunMax, runMs);
+                perfDrawMax = std::max(perfDrawMax, drawMs);
+                perfPresMax = std::max(perfPresMax, presMs);
+                perfLoopMax = std::max(perfLoopMax, loopMs);
+                if (perfFrames % 300 == 0)
+                {
+                    const double n = (double)perfFrames;
+                    fprintf(stderr, "[gba-perf] %llu pictures, %llu game frames: run %.2f draw %.2f present %.2f loop %.2f ms "
+                            "(max %.1f/%.1f/%.1f/%.1f), lock=%d per=%d\n",
+                            (unsigned long long)perfFrames, (unsigned long long)perfGameFrames,
+                            (double)perfRunTicks / n / freq * 1000.0,
+                            (double)perfDrawTicks / n / freq * 1000.0,
+                            (double)perfPresTicks / n / freq * 1000.0,
+                            ((double)perfRunTicks + perfDrawTicks + perfPresTicks) / n / freq * 1000.0,
+                            perfRunMax, perfDrawMax, perfPresMax, perfLoopMax,
+                            (int)lockToVsync, perFrame);
+                    fflush(stderr);
+                    perfFrames = 0;
+                    perfGameFrames = 0;
+                    perfRunTicks = perfDrawTicks = perfPresTicks = 0;
+                    perfRunMax = perfDrawMax = perfPresMax = perfLoopMax = 0;
+                }
+            }
             const bool wasUnpaced = presentClock.unpaced;
             if (realTime && presentClock.Observe((double)(SDL_GetPerformanceCounter() - beforePresent) / freq))
             {
@@ -6806,7 +7195,7 @@ struct App
                 vsyncCheckStart = SDL_GetPerformanceCounter();
                 vsyncCheckFrames = 0;
             }
-            if (testMode && realTime && core && screen == PLAY && !shotTaken)
+            if (realTime && core && screen == PLAY && !shotTaken && !paused)
             {
                 if (!playStart)
                 {
@@ -6833,15 +7222,29 @@ struct App
             }
             if (realTime && !lockToVsync)
             {
-                // (No vsync, or not at 60 Hz: don't spin faster than needed.)
-                const double spent = (double)(SDL_GetPerformanceCounter() - now) / freq;
+                // (No working vsync, or not at 60 Hz: pace by a precise deadline. sleep_for
+                // alone overshoots on the Switch, so sleep to 1.5 ms before the deadline and
+                // yield for the rest; the audio queue is then fed at even 1/60 s intervals.)
+                const Uint64 after = SDL_GetPerformanceCounter();
+                const double spent = (double)(after - now) / freq;
                 const double wait = presentClock.Wait(spent);
-                if (wait > 0) std::this_thread::sleep_for(std::chrono::duration<double>(wait));
+                if (wait > 0)
+                {
+                    const Uint64 deadline = after + (Uint64)(wait * (double)freq);
+                    for (;;)
+                    {
+                        const Uint64 cur = SDL_GetPerformanceCounter();
+                        if (cur >= deadline) break;
+                        const double left = (double)(deadline - cur) / (double)freq;
+                        if (left > 0.0015) std::this_thread::sleep_for(std::chrono::duration<double>(left - 0.001));
+                        else std::this_thread::yield();
+                    }
+                }
                 else if (spent < 0.002) SDL_Delay(1);
             }
             frame++;
         }
-        if (testMode && realTime && playStart)
+        if (realTime && playStart)
         {
             SDL_RendererInfo info{};
             SDL_GetRendererInfo(ren, &info);
@@ -6852,11 +7255,11 @@ struct App
             char how[64];
             if (lockToVsync) snprintf(how, sizeof how, "a frame every %d vsync%s", perFrame, perFrame > 1 ? "s" : "");
             else snprintf(how, sizeof how, "by the clock");
-            printf("realtime: %s, %dx%d, screen %d Hz, %s: %llu game frames in %.2f s (%.2f a second), "
+            fprintf(stderr, "[gba-realtime] %s, %dx%d, screen %d Hz, %s: %llu game frames in %.2f s (%.2f a second), "
                    "%d pictures, %d gaps over 25 ms, longest %.1f ms, %d of %d frames unevenly spaced (%.1f%%)\n",
                    info.name ? info.name : "?", ww, wh, refresh, how, n, secs, secs > 0 ? n / secs : 0.0, pictures, gaps,
                    longest * 1000, uneven, spaced, spaced ? 100.0 * uneven / spaced : 0.0);
-            fflush(stdout);
+            fflush(stderr);
         }
         if (core) Stop();
         return 0;
@@ -6889,7 +7292,13 @@ bool InitSdl()
     SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON, "1");
     SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON_SMALL, "1");
 #endif
-    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0)
+#if defined(__SWITCH2__)
+    // (Switch 2 audio is libnx audren directly; SDL's audio subsystem is not used there.)
+    Uint32 subsystems = SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER;
+#else
+    Uint32 subsystems = SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER;
+#endif
+    if (SDL_Init(subsystems) != 0)
     {
         fprintf(stderr, "SDL: %s\n", SDL_GetError());
         return false;
````

---

## 5. 3D rendering changes

The DS 3D rendering and widescreen 3D picture on Switch 2 use OpenGL (OunceVK/Zink/NVK) instead of the Switch 1 drako3d wide-GPU backend, and the frontend now supports separate EGL contexts on the two GL-using threads.

### 5.1 Backend selection (`melonDS/src/GPU3D_WideGpu.cpp`)

Under `__SWITCH2__` with `OGLRENDERER_ENABLED`, `MakeBackend()` immediately returns `WideGpuMakeGL(info)`. Reason documented in code: creating a drako3d device on Switch 2 first makes OunceVK's Vulkan physical-device enumeration fail (`VK_ERROR_INITIALIZATION_FAILED`) when SDL later creates its GL renderer (observed on White: deko3D probe succeeded, then no window could be created). drako3d remains linked for the GPU3D probe test, but actual wide/DS 3D uses OpenGL until coexistence is solved. Switch 1 keeps `#elif defined(SSR_DEKO3D)` -> `WideGpuMakeDeko`, PC/other GL builds keep `#elif defined(OGLRENDERER_ENABLED)` -> `WideGpuMakeGL`.

Exact diff:

````diff
diff --git a/melonDS/src/GPU3D_WideGpu.cpp b/melonDS/src/GPU3D_WideGpu.cpp
index 80e35b2..52abba5 100644
--- a/melonDS/src/GPU3D_WideGpu.cpp
+++ b/melonDS/src/GPU3D_WideGpu.cpp
@@ -27,7 +27,14 @@ namespace
 std::unique_ptr<WideGpuBackend> MakeBackend(std::string& info, bool small)
 {
     (void)small;
-#ifdef SSR_DEKO3D
+#if defined(__SWITCH2__) && defined(OGLRENDERER_ENABLED)
+    // Switch 2: creating a drako3d device first makes OunceVK's Vulkan enumeration fail
+    // afterwards (VK_ERROR_INITIALIZATION_FAILED when SDL creates its GL renderer, seen
+    // on White: the deko3D probe succeeded, then no window could be created), so the
+    // widescreen world and the DS-resolution picture use OpenGL (Zink/NVK) there until
+    // that coexistence is solved. drako3d stays linked for the GPU3D test.
+    return WideGpuMakeGL(info);
+#elif defined(SSR_DEKO3D)
     return WideGpuMakeDeko(info, small);
 #elif defined(OGLRENDERER_ENABLED)
     return WideGpuMakeGL(info);
````

### 5.2 Deko backend header (`melonDS/src/GPU3D_WideGpu_Deko.cpp`)

Includes `<drako3d.h>` instead of `<deko3d.h>` on Switch 2. The drako3d C API keeps the `dk*` function/type names, so the rest of the deep backend code is unchanged.

Exact diff:

````diff
diff --git a/melonDS/src/GPU3D_WideGpu_Deko.cpp b/melonDS/src/GPU3D_WideGpu_Deko.cpp
index c77cd7e..f0df688 100644
--- a/melonDS/src/GPU3D_WideGpu_Deko.cpp
+++ b/melonDS/src/GPU3D_WideGpu_Deko.cpp
@@ -15,7 +15,11 @@
 #include <cstdio>
 #include <cstdlib>
 #include <cstring>
+#ifdef __SWITCH2__
+#include <drako3d.h> // deko3d's Switch 2 successor: same C API (dk* names)
+#else
 #include <deko3d.h>
+#endif
 #include <switch.h>

 #include "deko_shaders/wide_vsh_dksh.h"
````

### 5.3 OpenGL wide-GPU backend (`melonDS/src/GPU3D_WideGpu_GL.cpp`)

Three functional changes:

1. **OpenGL ES compatible depth/stencil format**: in `MakeTargets()`, Switch 2 uses `glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h)` instead of `GL_DEPTH32F_STENCIL8`. `GL_DEPTH32F_STENCIL8` is a desktop-GL format and on OunceVK/Zink's GLES context left the framebuffer incomplete (3D never rendered). `GL_DEPTH24_STENCIL8` is core OpenGL ES and sufficient for DS 3D.
2. **Framebuffer diagnostics** (Switch 2 only): logs `[widegpu-diag]` GL version/renderer once; entry error/state; MainFBO id/bound binding/error; framebuffer status after color0, after RG32UI attribute attachment, after depth attachment; FinalFBO id/bound/error and status after color0. Used to diagnose the incomplete-framebuffer/missing 3D issue; note these are diagnostic `glGetError`/status calls on the render path and can be removed later if noise/perf matters, but they are currently present.
3. **Widescreen GL worker thread placement**: `Run()` now calls `SsrHelperThreadStart(1)` under `#ifdef __SWITCH__` (cores 1/2 at default helper priority) so the worker does not compete with emulation on core 0. This complements `WideGpuGLThreaded` being enabled on Switch 2 in `frontend/main.cpp`.

Exact diff:

````diff
diff --git a/melonDS/src/GPU3D_WideGpu_GL.cpp b/melonDS/src/GPU3D_WideGpu_GL.cpp
index a7ea311..9cc265d 100644
--- a/melonDS/src/GPU3D_WideGpu_GL.cpp
+++ b/melonDS/src/GPU3D_WideGpu_GL.cpp
@@ -17,6 +17,7 @@
 #include <mutex>
 #include <thread>
 #include "OpenGLSupport.h"
+#include "SsrThreads.h"
 #ifdef __ANDROID__
 #include <sched.h>
 #include <unistd.h>
@@ -393,21 +394,64 @@ private:
         FreeTargets();
         W = w;
         H = h;
+#ifdef __SWITCH2__
+        {
+            static bool loggedVersion = false;
+            if (!loggedVersion)
+            {
+                loggedVersion = true;
+                const char* ver = (const char*)glGetString(GL_VERSION);
+                const char* ren = (const char*)glGetString(GL_RENDERER);
+                fprintf(stderr, "[widegpu-diag] GL_VERSION=%s RENDERER=%s\n", ver ? ver : "(null)", ren ? ren : "(null)");
+            }
+            fprintf(stderr, "[widegpu-diag] MakeTargets %dx%d errAtEntry=0x%x\n", w, h, glGetError());
+        }
+#endif
         ColorTex = Texture(GL_RGBA8, w, h);
         AttrTex = Texture(GL_RG32UI, w, h);
         FinalTex = Texture(GL_RGBA8, w, h);
         glGenRenderbuffers(1, &DepthRB);
         glBindRenderbuffer(GL_RENDERBUFFER, DepthRB);
+#ifdef __SWITCH2__
+        // OunceVK/Zink (OpenGL ES): DEPTH32F_STENCIL8 is desktop-GL only and leaves the
+        // framebuffer incomplete there; depth24/stencil8 is core ES and plenty for DS 3D.
+        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
+#else
         glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH32F_STENCIL8, w, h);
+#endif
         glGenFramebuffers(1, &MainFBO);
         glBindFramebuffer(GL_FRAMEBUFFER, MainFBO);
+#ifdef __SWITCH2__
+        { GLint bound = 0; glGetIntegerv(GL_FRAMEBUFFER_BINDING, &bound);
+          fprintf(stderr, "[widegpu-diag] MainFBO=%u bound=%d err=0x%x\n", MainFBO, bound, glGetError()); }
+#endif
         glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ColorTex, 0);
+#ifdef __SWITCH2__
+        fprintf(stderr, "[widegpu-diag] %dx%d after color0: status=0x%x err=0x%x\n", w, h,
+                glCheckFramebufferStatus(GL_FRAMEBUFFER), glGetError());
+#endif
         glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, AttrTex, 0);
+#ifdef __SWITCH2__
+        fprintf(stderr, "[widegpu-diag] after attr(RG32UI): status=0x%x err=0x%x\n",
+                glCheckFramebufferStatus(GL_FRAMEBUFFER), glGetError());
+#endif
         glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, DepthRB);
+#ifdef __SWITCH2__
+        fprintf(stderr, "[widegpu-diag] after depth: status=0x%x err=0x%x\n",
+                glCheckFramebufferStatus(GL_FRAMEBUFFER), glGetError());
+#endif
         if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) fprintf(stderr, "[widegpu] main framebuffer incomplete\n");
         glGenFramebuffers(1, &FinalFBO);
         glBindFramebuffer(GL_FRAMEBUFFER, FinalFBO);
+#ifdef __SWITCH2__
+        { GLint bound = 0; glGetIntegerv(GL_FRAMEBUFFER_BINDING, &bound);
+          fprintf(stderr, "[widegpu-diag] FinalFBO=%u bound=%d err=0x%x\n", FinalFBO, bound, glGetError()); }
+#endif
         glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, FinalTex, 0);
+#ifdef __SWITCH2__
+        fprintf(stderr, "[widegpu-diag] final after color0: status=0x%x err=0x%x\n",
+                glCheckFramebufferStatus(GL_FRAMEBUFFER), glGetError());
+#endif
         if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) fprintf(stderr, "[widegpu] final framebuffer incomplete\n");
         glBindBuffer(GL_PIXEL_PACK_BUFFER, ReadPBO);
         glBufferData(GL_PIXEL_PACK_BUFFER, (size_t)w * h * 4, nullptr, GL_STREAM_READ);
@@ -556,6 +600,11 @@ public:
 private:
     void Run()
     {
+#ifdef __SWITCH__
+        // A widescreen drawing thread: cores 1/2, at the default helper priority, so it
+        // does not compete with the emulation on core 0.
+        SsrHelperThreadStart(1);
+#endif
 #ifdef __ANDROID__
         KeepOffSmallCores();
 #endif
````

### 5.4 Per-thread EGL contexts (`frontend/glcontext.cpp`)

This is what makes two GL contexts work on Switch 2:

- Previously `glcontext.cpp` had one global `OurDisplay/OurContext/OurSurface/Prev...` state. It is replaced by `struct GLThreadState` and `static thread_local GLThreadState Tls`, so each thread that calls `SsrCreateGLContext` gets its own EGL display/context/surface and saved previous state. The DS-resolution 3D renderer creates a context on the service thread; the widescreen OpenGL worker creates another on its own thread and keeps it current for its lifetime; one EGL context cannot be current on two threads.
- `SsrSetSdlContext` records `SdlThreadId`. `SsrLeaveGLContext` only restores SDL's window/context if called on that owner thread; the worker restores its own saved EGL context instead. This prevents the GL worker from stealing/clobbering SDL's current context.
- `SsrEnterGLContext`/`SsrLeaveGLContext`/`SsrReleaseGLContext` operate on `Tls` rather than globals. `SsrReleaseGLContext` now also destroys the thread's EGL context and off-screen surface (if any) and resets `Created`, avoiding leaked contexts/surfaces for the wide worker.
- GL function loader (`gladLoadGLLoader`) is guarded by `GladMutex`/`GladLoaded` so the entry points are loaded once and reused by later per-thread contexts (Mesa's dispatch serves all contexts). Previously each context creation reloaded GLAD.
- `SsrCreateGLContext` is serialized by `CreateMutex` during display/config/context creation, but still makes the new context current on the calling thread. If the thread already created its context (`Tls.Created`), it simply re-enters/makes it current and reports renderer/version instead of creating another.
- `SsrEnterGLContext` uses `Tls.Display/Surface/Context`; failure path resets `Tls.Context`; success sets `Tls.Created = true`.

Behavioral note: this file is shared EGL code, not `#ifdef __SWITCH2__`-guarded. It fixes thread-safety for all EGL platforms and is required for Switch 2's GL worker; see Section 1 for how to isolate it if Switch 1 must remain untouched.

Exact diff:

````diff
diff --git a/frontend/glcontext.cpp b/frontend/glcontext.cpp
index 129eee6..e1376b5 100644
--- a/frontend/glcontext.cpp
+++ b/frontend/glcontext.cpp
@@ -5,6 +5,8 @@
 #include <EGL/eglext.h>
 #include <cstdio>
 #include <cstring>
+#include <mutex>
+#include <thread>
 #ifdef __APPLE__
 #include <SDL.h>
 #else
@@ -15,7 +17,6 @@
 #define EGL_PLATFORM_SURFACELESS_MESA 0x31DD
 #endif

-// The context made by SsrCreateGLContext, and what was current before SsrEnterGLContext.
 // Android: OpenGL ES 3.2 (there is no desktop OpenGL on a phone); elsewhere desktop OpenGL.
 #ifdef __ANDROID__
 static const EGLenum OurApi = EGL_OPENGL_ES_API;
@@ -24,15 +25,35 @@ static const EGLint OurRenderable = 0x0040; // EGL_OPENGL_ES3_BIT
 static const EGLenum OurApi = EGL_OPENGL_API;
 static const EGLint OurRenderable = EGL_OPENGL_BIT;
 #endif
-static EGLDisplay OurDisplay = EGL_NO_DISPLAY;
-static EGLContext OurContext = EGL_NO_CONTEXT;
-static EGLSurface OurSurface = EGL_NO_SURFACE;
-static EGLDisplay PrevDisplay = EGL_NO_DISPLAY;
-static EGLSurface PrevDraw = EGL_NO_SURFACE, PrevRead = EGL_NO_SURFACE;
-static EGLContext PrevContext = EGL_NO_CONTEXT;
-static EGLenum PrevApi = EGL_OPENGL_ES_API;
+
+// A context per thread. The DS-resolution 3D renderer creates one on the service
+// (main) thread; the widescreen world's OpenGL worker creates another on its own
+// thread. They must not share one EGL context: a context can be current on one
+// thread at a time, and the worker keeps its context current for its lifetime.
+struct GLThreadState
+{
+    EGLDisplay Display = EGL_NO_DISPLAY;
+    EGLContext Context = EGL_NO_CONTEXT;
+    EGLSurface Surface = EGL_NO_SURFACE;
+    EGLDisplay PrevDisplay = EGL_NO_DISPLAY;
+    EGLSurface PrevDraw = EGL_NO_SURFACE, PrevRead = EGL_NO_SURFACE;
+    EGLContext PrevContext = EGL_NO_CONTEXT;
+    EGLenum PrevApi = EGL_OPENGL_ES_API;
+    bool Created = false;
+};
+static thread_local GLThreadState Tls;
+
 static SDL_Window* SdlWindow = nullptr;
 static SDL_GLContext SdlContext = nullptr;
+static std::thread::id SdlThreadId;
+
+// The first SsrCreateGLContext loads the OpenGL entry points; later ones on other
+// threads reuse them. (The same Mesa dispatch serves every context.)
+static std::mutex GladMutex;
+static bool GladLoaded = false;
+// Serialises display/config/context creation. Each thread still makes its own
+// context current after this returns.
+static std::mutex CreateMutex;

 void* SsrGLGetProc(const char* name)
 {
@@ -43,34 +64,37 @@ void SsrSetSdlContext(void* window, void* context)
 {
     SdlWindow = static_cast<SDL_Window*>(window);
     SdlContext = static_cast<SDL_GLContext>(context);
+    SdlThreadId = std::this_thread::get_id();
 }

 static void SavePrevious()
 {
-    PrevApi = eglQueryAPI();
-    PrevDisplay = eglGetCurrentDisplay();
-    PrevDraw = eglGetCurrentSurface(EGL_DRAW);
-    PrevRead = eglGetCurrentSurface(EGL_READ);
-    PrevContext = eglGetCurrentContext();
+    Tls.PrevApi = eglQueryAPI();
+    Tls.PrevDisplay = eglGetCurrentDisplay();
+    Tls.PrevDraw = eglGetCurrentSurface(EGL_DRAW);
+    Tls.PrevRead = eglGetCurrentSurface(EGL_READ);
+    Tls.PrevContext = eglGetCurrentContext();
 }

 void SsrEnterGLContext()
 {
     SavePrevious();
     eglBindAPI(OurApi);
-    eglMakeCurrent(OurDisplay, OurSurface, OurSurface, OurContext);
+    eglMakeCurrent(Tls.Display, Tls.Surface, Tls.Surface, Tls.Context);
 }

 void SsrLeaveGLContext()
 {
     // A rejected context has no GL entry points yet. Leave still restores the API/context
     // captured before creation, so the software renderer can take over safely.
-    if (OurContext != EGL_NO_CONTEXT && eglGetCurrentContext() == OurContext)
+    if (Tls.Context != EGL_NO_CONTEXT && eglGetCurrentContext() == Tls.Context)
     {
         if (glad_glFlush) glFlush();
-        eglMakeCurrent(OurDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
+        eglMakeCurrent(Tls.Display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
     }
-    if (SdlWindow && SdlContext)
+    // Only the thread that owns SDL's window/context may restore it. The widescreen
+    // OpenGL worker has its own context and must not touch SDL.
+    if (SdlWindow && SdlContext && std::this_thread::get_id() == SdlThreadId)
     {
         // SDL thinks its context never stopped being current and would skip making it current
         // again, so it is let go of first.
@@ -79,18 +103,29 @@ void SsrLeaveGLContext()
     }
     else
     {
-        eglBindAPI(PrevApi);
-        if (PrevContext != EGL_NO_CONTEXT)
-            eglMakeCurrent(PrevDisplay, PrevDraw, PrevRead, PrevContext);
+        eglBindAPI(Tls.PrevApi);
+        if (Tls.PrevContext != EGL_NO_CONTEXT)
+            eglMakeCurrent(Tls.PrevDisplay, Tls.PrevDraw, Tls.PrevRead, Tls.PrevContext);
     }
 }

 void SsrReleaseGLContext()
 {
-    if (OurContext != EGL_NO_CONTEXT && eglGetCurrentContext() == OurContext)
+    if (Tls.Context != EGL_NO_CONTEXT)
     {
-        if (glad_glFlush) glFlush();
-        eglMakeCurrent(OurDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
+        if (eglGetCurrentContext() == Tls.Context)
+        {
+            if (glad_glFlush) glFlush();
+            eglMakeCurrent(Tls.Display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
+        }
+        eglDestroyContext(Tls.Display, Tls.Context);
+        Tls.Context = EGL_NO_CONTEXT;
+        if (Tls.Surface != EGL_NO_SURFACE)
+        {
+            eglDestroySurface(Tls.Display, Tls.Surface);
+            Tls.Surface = EGL_NO_SURFACE;
+        }
+        Tls.Created = false;
     }
 }

@@ -103,6 +138,24 @@ static std::string EglError(const char* what)

 bool SsrCreateGLContext(std::string& info)
 {
+    std::lock_guard<std::mutex> createLock(CreateMutex);
+
+    if (Tls.Created)
+    {
+        // Already made on this thread (the worker keeps its context current, so this is only
+        // a re-entry): make it current again and report it.
+        eglBindAPI(OurApi);
+        if (!eglMakeCurrent(Tls.Display, Tls.Surface, Tls.Surface, Tls.Context))
+        {
+            info = EglError("eglMakeCurrent(existing)");
+            return false;
+        }
+        const char* renderer = (const char*)glGetString(GL_RENDERER);
+        const char* version = (const char*)glGetString(GL_VERSION);
+        info = std::string(renderer ? renderer : "?") + ", OpenGL " + (version ? version : "?");
+        return true;
+    }
+
     // A display without a window: Mesa's surfaceless platform where there is one (a PC
     // without a desktop, as in the headless tests), otherwise the default display.
     EGLDisplay display = EGL_NO_DISPLAY;
@@ -184,9 +237,9 @@ bool SsrCreateGLContext(std::string& info)
     }
     // Drawing goes into the renderer's own framebuffers, so no surface is needed where EGL
     // allows that (EGL_KHR_surfaceless_context); otherwise a small off-screen one.
-    OurDisplay = display;
-    OurContext = context;
-    OurSurface = EGL_NO_SURFACE;
+    Tls.Display = display;
+    Tls.Context = context;
+    Tls.Surface = EGL_NO_SURFACE;
     if (!eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, context))
     {
         const std::string surfacelessError = EglError("eglMakeCurrent without a surface");
@@ -205,16 +258,24 @@ bool SsrCreateGLContext(std::string& info)
             info = surfacelessError + "; " + (surface == EGL_NO_SURFACE ? std::string("no off-screen surface") : EglError("eglMakeCurrent(off-screen)"))
                 + "; EGL extensions: " + (ext ? ext : "?");
             eglDestroyContext(display, context);
-            OurContext = EGL_NO_CONTEXT;
+            Tls.Context = EGL_NO_CONTEXT;
             return false;
         }
-        OurSurface = surface;
+        Tls.Surface = surface;
     }
-    if (!gladLoadGLLoader((GLADloadproc)eglGetProcAddress))
     {
-        info = "the OpenGL functions could not be loaded";
-        return false;
+        std::lock_guard<std::mutex> gladLock(GladMutex);
+        if (!GladLoaded)
+        {
+            if (!gladLoadGLLoader((GLADloadproc)eglGetProcAddress))
+            {
+                info = "the OpenGL functions could not be loaded";
+                return false;
+            }
+            GladLoaded = true;
+        }
     }
+    Tls.Created = true;
     const char* renderer = (const char*)glGetString(GL_RENDERER);
     const char* version = (const char*)glGetString(GL_VERSION);
     info = std::string(renderer ? renderer : "?") + ", OpenGL " + (version ? version : "?");
````

### 5.5 Threading and frontend integration (`frontend/main.cpp`)

`melonDS::WideGpuGLThreaded = !opt.headless` and `melonDS::WideGpuGLRelease = SsrReleaseGLContext` are now compiled for Switch 2 as well as PC (`#if !defined(__SWITCH__) || defined(__SWITCH2__)`). On Switch 1 the wide-GPU backend is drako3d and the GL worker is not used. On Switch 2 the backend is OpenGL (Section 5.1), so the frontend starts the GL worker thread (with its own per-thread EGL context from `glcontext.cpp`) and calls the release hook when done. `GLThreadRenderer` (DS-resolution 3D renderer) also uses `SsrCreateGLContext/SsrEnterGLContext/SsrLeaveGLContext`; it continues to run on the main/service thread and now has a separate context from the wide GL worker.

Exact diff (also includes the JIT literal-optimization diagnostic hunk):

````diff
diff --git a/frontend/main.cpp b/frontend/main.cpp
index f651829..b6149ae 100644
--- a/frontend/main.cpp
+++ b/frontend/main.cpp
@@ -1141,6 +1141,12 @@ static std::unique_ptr<NDS> MakeConsole(const std::vector<uint8_t>& rom, const s
     {
         JITArgs jit;
         if (getenv("SSR_JIT_NOFASTMEM")) jit.FastMemory = false;
+#ifdef __SWITCH2__
+        // DIAGNOSTIC (Switch 2 JIT crash isolation): literal optimizations embed guest
+        // literal values in compiled blocks; if BW games then run under the JIT, the
+        // fault is in literal invalidation/publishing interaction, not far calls.
+        jit.LiteralOptimizations = false;
+#endif
         args.JIT = jit;
     }
     else args.JIT = std::nullopt;
@@ -2609,9 +2615,10 @@ int main(int argc, char** argv)
         if (want && UseGpu3D) want = false; // (the 3D on the graphics chip draws the wide view itself)
         melonDS::GLThreadRenderer::CreateContext = SsrCreateGLContext;
         melonDS::WideGpuGLGetProc = SsrGLGetProc;
-#ifndef __SWITCH__
+#if !defined(__SWITCH__) || defined(__SWITCH2__)
         // In play its drawing goes on a thread of its own (the headless tests keep everything on
-        // their one thread).
+        // their one thread). On Switch 2 the wide-GPU backend is OpenGL, so it needs the worker
+        // thread (and its own EGL context) just as the PC build does; Switch 1 uses deko3D.
         melonDS::WideGpuGLThreaded = !opt.headless;
         melonDS::WideGpuGLRelease = SsrReleaseGLContext;
 #endif
````

### 5.6 Build/tooling support for 3D

`CMakeLists.txt` (Section 2.1) changes for Switch 2 select drako3d/uam2 and switch2 EGL library paths. `frontend/dekoprobe.cpp` (Section 3.1) and `GPU3D_WideGpu_Deko.cpp` (Section 5.2) use `<drako3d.h>`. `SsrThreads.h` already existed in the clean tree and is unchanged; its `SsrHelperThreadStart(1)` call is added to `GPU3D_WideGpu_GL.cpp`.

---

## 6. JIT changes

This is the most delicate part of the port. The summary of the design:

- Switch 1 melonDS JIT allocates a code memory heap slice, maps it executable with `svcMapProcessCodeMemory`, and writes through a second writable view mapped with `svcMapProcessMemory`. On Switch 2 under kaiHEN's game-role policy, those code-memory syscalls are blocked and **terminate the process outright** (no error return).
- Switch 2 instead uses libnx's JIT API backed by kaiHEN (`kaihen-jit.o` via `-lkaihen`): `jitCreate` gives a buffer with a writable staging view (RW) and an executable view (RX). Writes happen in RW; ranges must be explicitly published to RX with `kaihenJitPublishRanges`, and a range write must transition the JIT to writable (`jitTransitionToWritable`) before emitting. `jitClose` releases the code memory (called from `SsrJitRelease`/`Finish`/compiler destructor).
- Publication must (a) clean/clear the staging range to the point of unification first with `__builtin___clear_cache`, (b) include the rebased code-base offset `JitStagingBaseOffset` because `kaihenJitPublishRanges` takes offsets from `jitGetRwAddr()` (staging + 0) while the compiler's active code base sits after the shared thunks, and (c) split requests into at most 64 KiB pieces because larger single RO requests return success but leave RX stale on hardware. A publish failure aborts because executing stale RX bytes would run the previous contents (e.g. Reset BRK fill) rather than the compiled block.
- If `jitCreate` fails, `JitBroken` is set and `NDS::RunFrame` falls back to the interpreter instead of jumping into an unmapped JIT buffer.
- Fast memory (`SetUpSwitchFastMem`) is disabled on Switch 2, because its `svcMapProcessCodeMemory` setup would terminate the process. The JIT uses the existing non-fastmem checked-memory path.

### 6.1 `melonDS/src/ARMJIT_A64/ARMJIT_Compiler.cpp`

#### Hunk-by-hunk explanation

1. **Include `<kaihen.h>` under `__SWITCH2__`** (inside existing `#ifdef __SWITCH__` block) for `Jit`, `jitCreate`, `jitGetRwAddr`, `jitGetRxAddr`, `jitTransitionToWritable`, `jitClose`, and `kaihenJitPublishRanges`/`KaihenJitRange`.
2. **Switch 2 JIT globals and release helper**:
   - `static Jit g_jit = {}; static bool g_jitCreated = false;`
   - `SsrJitRelease()` under `__SWITCH2__` calls `jitClose(&g_jit)` if created, logs `[jit] Switch 2 JIT closed: 0x...`, clears flag, flushes stderr. The old Switch 1 `SsrJitRelease` (unmaps RW view/code memory) is retained in the `#else` branch. `extern "C"` symbol is called by `Compiler::~Compiler()` and `frontend/switch_platform.cpp::Finish()`.
3. **`Compiler::PublishJitRange(offset, size)` under `__SWITCH2__`**:
   - Guard `!g_jitCreated || size == 0`.
   - `base = JitStagingBaseOffset` (offset of compiler code base after thunks relative to `jitGetRwAddr()`).
   - `staging = jitGetRwAddr(&g_jit)`; `__builtin___clear_cache(staging + base + offset, staging + base + offset + size)` cleans dcache so kaiHEN's RO copy from another core sees current bytes (otherwise stale dirty lines/cache cause RX to contain Reset BRK fill).
   - Increments diagnostic `publishCount`; loops `done < size` with `piece = min(remaining, 64*1024)` (64 KiB max per RO request; empirically larger requests silently don't update RX). Calls `kaihenJitPublishRanges(&g_jit, &range, 1)` with `KaihenJitRange{(u64)(base + offset + done), (u64)piece}`.
   - Logs `[jit-diag] publish #N off=... size=... rc=0x...` for first 60 publishes or offsets >= `0x1C00000`; if `R_FAILED(rc)` logs `[jit] Switch 2 publish (...+...) failed: 0x...`, flushes stderr, and `abort()`.
4. **Constructor Switch 2 code-memory setup**:
   - `size_t jitTotalSize = 0;` declared before `#if` so Switch 2 can compute thunk size later.
   - Old Switch 1 path now guarded `#if defined(__SWITCH__) && !defined(__SWITCH2__)` (unchanged code: `ARMJIT_Global::Init`, heap code memory, `svcMapProcessCodeMemory`/`svcMapProcessMemory`, `SetCodeBase`, etc.).
   - New `#elif defined(__SWITCH2__)` path: `ARMJIT_Global::Init(); CodeMemBase = nullptr; constexpr size_t JitMemSize = ARMJIT_Global::CodeMemorySliceSize; jitTotalSize = JitMemSize;` logs `[jit] Switch 2 jitCreate (N bytes) calling...`, calls `jitCreate(&g_jit, JitMemSize)`, logs result. On success: `g_jitCreated = true; JitRWBase = jitGetRwAddr(&g_jit); JitRWStart = JitRWBase; JitRXStart = jitGetRxAddr(&g_jit); JitMemMainSize = JitMemSize;`. On failure: `JitBroken = true; JitRWBase = JitRWStart = JitRXStart = nullptr; JitMemMainSize = 0;`. Then `SetCodeBase(RW, RX)`.
   - Non-Switch path unchanged (`ARMJIT_Global::AllocateCodeMem`, `SetCodeBase` same pointer RW/RX).
   - Wraps thunk generation/JIT helper emission in `if (!IsJitBroken()) { ... }` so a failed `jitCreate` does not compile into null pointers.
   - After thunk generation and `SetCodeBase((u8*)GetRWPtr(), (u8*)GetRXPtr())` (which rebases code base past thunks), Switch 2 computes `jitThunksSize = jitTotalSize - JitMemMainSize - JitMemSecondarySize`, publishes thunks with `PublishJitRange(0, jitThunksSize)` **before** setting `JitStagingBaseOffset` (still 0, so the range is staging + 0), then sets `JitStagingBaseOffset = (u8*)GetRWPtr() - (u8*)jitGetRwAddr(&g_jit)` and logs `[jit] staging base offset N (thunks N)`. From then on all `PublishJitRange(offset, ...)` calls add this base.
   - `(void)jitTotalSize;` silences unused variable on non-Switch2 builds.
5. **`CompileBlock` publication**:
   - After memory-full checks (which may call `ResetBlockCache`/`Reset`), records `jitMainStart = GetCodeOffset()` and `jitSecStart = OtherCodeRegion`; calls `jitTransitionToWritable(&g_jit)` if created before emitting instructions (because main/secondary code writes go to RW staging and kaiHEN requires writable transition).
   - After emitting instructions/tail call and before `FlushIcache()`, publishes main range `PublishJitRange(jitMainStart, GetCodeOffset() - jitMainStart)` and, if `OtherCodeRegion > jitSecStart`, publishes secondary range from `jitSecStart` to `OtherCodeRegion` (patch functions emitted via `SwapCodeRegion`).
   - Returns the RX entry pointer as before. Ordering ensures block bytes are published to RX before it can execute.
6. **`Reset()`**:
   - Under `__SWITCH2__`, early return if `JitBroken`.
   - After filling main+secondary RW memory with `brk_0` (Reset BRK fill), calls `PublishJitRange(0, JitMemMainSize + JitMemSecondarySize)` (with `JitStagingBaseOffset` added internally) so RX also gets the BRK fill and does not keep executing stale old blocks/Reset code.
7. **LoadStore patch publication** is in `ARMJIT_LoadStore.cpp` (Section 6.3).

Exact diff:

````diff
diff --git a/melonDS/src/ARMJIT_A64/ARMJIT_Compiler.cpp b/melonDS/src/ARMJIT_A64/ARMJIT_Compiler.cpp
index 3515d14..5688610 100644
--- a/melonDS/src/ARMJIT_A64/ARMJIT_Compiler.cpp
+++ b/melonDS/src/ARMJIT_A64/ARMJIT_Compiler.cpp
@@ -18,6 +18,9 @@

 #ifdef __SWITCH__
 #include <switch.h>
+#ifdef __SWITCH2__
+#include <kaihen.h>
+#endif
 #endif

 #include "ARMJIT_Compiler.h"
@@ -218,6 +221,20 @@ void Compiler::PopRegs(bool saveHiRegs, bool saveRegsToBeChanged)
 }

 #ifdef __SWITCH__
+#if defined(__SWITCH2__)
+static Jit g_jit = {};
+static bool g_jitCreated = false;
+extern "C" void SsrJitRelease()
+{
+    if (g_jitCreated)
+    {
+        const Result r = jitClose(&g_jit);
+        fprintf(stderr, "[jit] Switch 2 JIT closed: 0x%x\n", (unsigned)r);
+        g_jitCreated = false;
+    }
+    fflush(stderr);
+}
+#else
 // (The code memory's two mappings, kept so that they can be given back at the program's end even if
 // the compiler is never destroyed: the Homebrew Menu cannot take the memory back while they are
 // there, and the console stays black instead of showing the game list.)
@@ -244,10 +261,61 @@ extern "C" void SsrJitRelease()
     fflush(stderr);
 }
 #endif
+#endif
+
+#ifdef __SWITCH2__
+// Publishes one range of the RW staging buffer to the RX view through kaiHEN's RO
+// helper (which also invalidates this thread's icache for the range). Publication is
+// the only thing that makes staged writes executable; executing stale RX bytes would
+// run the previous contents, so a failure here is fatal rather than silent.
+void Compiler::PublishJitRange(size_t offset, size_t size)
+{
+    if (!g_jitCreated || size == 0)
+        return;
+    // The compiler's code base was rebased past the shared thunks, but
+    // kaihenJitPublishRanges takes offsets from jitGetRwAddr() (staging + 0).
+    // Add the rebase here: callers pass offsets relative to the current code
+    // base, as the emitter's GetCodeOffset() gives them. Without this, every
+    // block publish is shifted down by the thunks size, re-publishes the
+    // thunks and leaves the real block unpublished in RX.
+    const size_t base = JitStagingBaseOffset;
+    // Clean the staging bytes to the point of unification first: RO copies them into the
+    // RX view from another core, and dirty lines still in this core's dcache would not
+    // be seen by that copy (the tiny test programs happened to publish fresh lines;
+    // compiling real blocks leaves the lines dirty in bulk, and stale copies execute
+    // the Reset BRK fill instead of the block).
+    u8* staging = (u8*)jitGetRwAddr(&g_jit);
+    __builtin___clear_cache(staging + base + offset, staging + base + offset + size);
+    // One RO request carries at most 64 KiB (measured on hardware by the melonDS NX2
+    // port, whose PublishCode chunks the same way): a larger single request (our
+    // 33.5 MiB Reset publish) returns success but leaves the RX view stale, so the
+    // next blocks execute the Reset BRK fill instead of their code.
+    static int publishCount = 0;
+    publishCount++;
+    for (size_t done = 0; done < size;)
+    {
+        size_t piece = size - done;
+        if (piece > 64 * 1024)
+            piece = 64 * 1024;
+        KaihenJitRange range{(u64)(base + offset + done), (u64)piece};
+        const Result rc = kaihenJitPublishRanges(&g_jit, &range, 1);
+        if (publishCount <= 60 || base + offset >= 0x1C00000)
+            fprintf(stderr, "[jit-diag] publish #%d off=%zu size=%zu rc=0x%x\n", publishCount, base + offset + done, piece, (unsigned)rc);
+        if (R_FAILED(rc))
+        {
+            fprintf(stderr, "[jit] Switch 2 publish (%zu+%zu) failed: 0x%x\n", base + offset + done, piece, (unsigned)rc);
+            fflush(stderr);
+            abort();
+        }
+        done += piece;
+    }
+}
+#endif

 Compiler::Compiler(melonDS::NDS& nds) : Arm64Gen::ARM64XEmitter(), NDS(nds)
 {
-#ifdef __SWITCH__
+    size_t jitTotalSize = 0;
+#if defined(__SWITCH__) && !defined(__SWITCH2__)
     // ssrecomp: the code memory is a heap buffer made executable with svcMapProcessCodeMemory,
     // and written through a second, writable view of it (svcMapProcessMemory). JitMemSize was
     // missing from melonDS 1.1; 32 MB is the size of a code memory slice elsewhere.
@@ -297,6 +365,36 @@ Compiler::Compiler(melonDS::NDS& nds) : Arm64Gen::ARM64XEmitter(), NDS(nds)

     SetCodeBase((u8*)JitRWStart, (u8*)JitRXStart);
     JitMemMainSize = JitMemSize;
+#elif defined(__SWITCH2__)
+    // Switch 2 (kaiHEN): game-role policy blocks svcMapProcessCodeMemory, so the code
+    // memory is a libnx JIT buffer backed by kaihen-jit.o (linked with -lkaihen):
+    // writes go to the RW staging buffer and are published to the RX view with
+    // kaihenJitPublishRanges (see CompileBlock/Reset). If creation fails, JitBroken
+    // makes NDS::RunFrame fall back to the interpreter instead of executing through
+    // a mapping that was never made.
+    ARMJIT_Global::Init();
+    CodeMemBase = nullptr;
+    constexpr size_t JitMemSize = ARMJIT_Global::CodeMemorySliceSize;
+    jitTotalSize = JitMemSize;
+    fprintf(stderr, "[jit] Switch 2 jitCreate (%zu bytes) calling...\n", JitMemSize);
+    const Result rc = jitCreate(&g_jit, JitMemSize);
+    fprintf(stderr, "[jit] Switch 2 jitCreate (%zu bytes): 0x%x\n", JitMemSize, (unsigned)rc);
+    fflush(stderr);
+    if (R_SUCCEEDED(rc))
+    {
+        g_jitCreated = true;
+        JitRWBase = jitGetRwAddr(&g_jit);
+        JitRWStart = JitRWBase;
+        JitRXStart = jitGetRxAddr(&g_jit);
+        JitMemMainSize = JitMemSize;
+    }
+    else
+    {
+        JitBroken = true;
+        JitRWBase = JitRWStart = JitRXStart = nullptr;
+        JitMemMainSize = 0;
+    }
+    SetCodeBase((u8*)JitRWStart, (u8*)JitRXStart);
 #else
     ARMJIT_Global::Init();

@@ -306,6 +404,8 @@ Compiler::Compiler(melonDS::NDS& nds) : Arm64Gen::ARM64XEmitter(), NDS(nds)
     SetCodeBase(reinterpret_cast<u8*>(CodeMemBase), reinterpret_cast<u8*>(CodeMemBase));
     JitMemMainSize = ARMJIT_Global::CodeMemorySliceSize;
 #endif
+    if (!IsJitBroken())
+    {
     SetCodePtr(0);

     for (int i = 0; i < 3; i++)
@@ -501,6 +601,19 @@ Compiler::Compiler(melonDS::NDS& nds) : Arm64Gen::ARM64XEmitter(), NDS(nds)
     JitMemMainSize -= JitMemSecondarySize;

     SetCodeBase((u8*)GetRWPtr(), (u8*)GetRXPtr());
+
+#ifdef __SWITCH2__
+    const size_t jitThunksSize = jitTotalSize - JitMemMainSize - JitMemSecondarySize;
+    // The thunks live at staging + 0; JitStagingBaseOffset is still 0 here.
+    PublishJitRange(0, jitThunksSize);
+    // Code offsets from now on are relative to the rebased code base, i.e.
+    // staging + jitThunksSize. PublishJitRange adds this to every offset.
+    JitStagingBaseOffset = (size_t)((u8*)GetRWPtr() - (u8*)jitGetRwAddr(&g_jit));
+    fprintf(stderr, "[jit] staging base offset %zu (thunks %zu)\n",
+            JitStagingBaseOffset, jitThunksSize);
+#endif
+    }
+    (void)jitTotalSize; // (only read by the Switch 2 publish above)
 }

 Compiler::~Compiler()
@@ -734,6 +847,16 @@ JitBlockEntry Compiler::CompileBlock(ARM* cpu, bool thumb, FetchedInstr instrs[]

     JitBlockEntry res = (JitBlockEntry)GetRXPtr();

+#ifdef __SWITCH2__
+    // Ranges written by this compile (main region here, secondary region for patch
+    // functions emitted via SwapCodeRegion), published before the block can run.
+    // Recorded after the memory-full checks above, which may have reset the cache.
+    const ptrdiff_t jitMainStart = GetCodeOffset();
+    const ptrdiff_t jitSecStart = OtherCodeRegion;
+    if (g_jitCreated)
+        jitTransitionToWritable(&g_jit);
+#endif
+
     Thumb = thumb;
     Num = cpu->Num;
     CurCPU = cpu;
@@ -869,6 +992,12 @@ JitBlockEntry Compiler::CompileBlock(ARM* cpu, bool thumb, FetchedInstr instrs[]
         ADD(RCycles, RCycles, ConstantCycles);
     QuickTailCall(X0, ARM_Ret);

+#ifdef __SWITCH2__
+    PublishJitRange((size_t)jitMainStart, (size_t)(GetCodeOffset() - jitMainStart));
+    if (OtherCodeRegion > jitSecStart)
+        PublishJitRange((size_t)jitSecStart, (size_t)(OtherCodeRegion - jitSecStart));
+#endif
+
     FlushIcache();

     return res;
@@ -876,6 +1005,10 @@ JitBlockEntry Compiler::CompileBlock(ARM* cpu, bool thumb, FetchedInstr instrs[]

 void Compiler::Reset()
 {
+#ifdef __SWITCH2__
+    if (JitBroken)
+        return;
+#endif
     LoadStorePatches.clear();

     SetCodePtr(0);
@@ -885,6 +1018,10 @@ void Compiler::Reset()

     for (int i = 0; i < (JitMemMainSize + JitMemSecondarySize) / 4; i++)
         *(((u32*)GetRWPtr()) + i) = brk_0;
+
+#ifdef __SWITCH2__
+    PublishJitRange(0, (size_t)(JitMemMainSize + JitMemSecondarySize));
+#endif
 }

 void Compiler::Comp_AddCycles_C(bool forceNonConstant)
````

### 6.2 `melonDS/src/ARMJIT_A64/ARMJIT_Compiler.h`

Adds under `__SWITCH2__`:
- `bool JitBroken = false;` — set when `jitCreate` fails; checked by `NDS::RunFrame` and `Reset`.
- `size_t JitStagingBaseOffset = 0;` — offset of compiler code base (post-thunks) from `jitGetRwAddr()`; added to every range publish.
- `void PublishJitRange(size_t offset, size_t size);` — main range publisher/chunker.
- `bool IsJitBroken() const` — returns `JitBroken` on Switch 2, false on all other platforms so existing code compiles unchanged.

Exact diff:

````diff
diff --git a/melonDS/src/ARMJIT_A64/ARMJIT_Compiler.h b/melonDS/src/ARMJIT_A64/ARMJIT_Compiler.h
index 35e1e1b..f06fd7e 100644
--- a/melonDS/src/ARMJIT_A64/ARMJIT_Compiler.h
+++ b/melonDS/src/ARMJIT_A64/ARMJIT_Compiler.h
@@ -274,6 +274,25 @@ public:
     void* JitRWBase;
     void* JitRWStart;
     void* JitRXStart;
+#ifdef __SWITCH2__
+    // kaiHEN blocks svcMapProcessCodeMemory for game-role homebrew: the code
+    // memory is a libnx JIT buffer (staging RW + RO-published RX, see
+    // ARMJIT_Compiler.cpp). JitBroken means jitCreate failed and the caller
+    // must run the interpreter instead (NDS::RunFrame checks IsJitBroken()).
+    bool JitBroken = false;
+    // Offset of the rebased code base (past the shared thunks) from
+    // jitGetRwAddr(). PublishJitRange adds it to code-relative offsets.
+    size_t JitStagingBaseOffset = 0;
+    void PublishJitRange(size_t offset, size_t size);
+#endif
+    bool IsJitBroken() const
+    {
+#ifdef __SWITCH2__
+        return JitBroken;
+#else
+        return false;
+#endif
+    }
 #endif
     void* CodeMemBase;

````

### 6.3 `melonDS/src/ARMJIT_A64/ARMJIT_LoadStore.cpp`

In `RewriteMemAccess(u8* pc)`, after writing a load/store patch into RW staging and calling `FlushIcacheSection`, Switch 2 calls `PublishJitRange((size_t)(pcOffset + patch.PatchOffset), (size_t)patch.PatchSize)`. This ensures that if the fastmem fault handler patches a block and resumes at the patched RX address, the patched bytes are also visible in RX. As the code comment notes, fastmem is currently off on Switch 2 (`SetUpSwitchFastMem` returns false), so this path is dormant there today, but is correct if fastmem is ever re-enabled.

Exact diff:

````diff
diff --git a/melonDS/src/ARMJIT_A64/ARMJIT_LoadStore.cpp b/melonDS/src/ARMJIT_A64/ARMJIT_LoadStore.cpp
index 68afab3..3430d0b 100644
--- a/melonDS/src/ARMJIT_A64/ARMJIT_LoadStore.cpp
+++ b/melonDS/src/ARMJIT_A64/ARMJIT_LoadStore.cpp
@@ -52,6 +52,13 @@ u8* Compiler::RewriteMemAccess(u8* pc)
         for (int i = 0; i < patch.PatchSize / 4 - 1; i++)
             HINT(HINT_NOP);
         FlushIcacheSection((u8*)pc + patch.PatchOffset, (u8*)GetRXPtr());
+#ifdef __SWITCH2__
+        // The patch was written to the RW staging buffer; publish it before the
+        // fault handler resumes execution at the patched RX address. (Fastmem is
+        // off on Switch 2, so this is dormant there today, but correct if it is
+        // ever re-enabled.)
+        PublishJitRange((size_t)(pcOffset + patch.PatchOffset), (size_t)patch.PatchSize);
+#endif

         SetCodePtrUnsafe(curCodeOffset);

````

### 6.4 `melonDS/src/ARMJIT_Memory.cpp`

At the very top of `ARMJIT_Memory::SetUpSwitchFastMem()`, under `__SWITCH2__`, logs `[jit] fast memory: off (Switch 2: code-memory syscalls blocked)` and returns `false`. This prevents the fatal `svcMapProcessCodeMemory`/`svcMapProcessMemory`/`svcSetProcessMemoryPermission` calls that kaiHEN's game-role policy blocks (process termination, no return status). The rest of the function (and the existing failure fallback path) is unchanged; returning false makes melonDS use the plain DS memory buffer with checked accesses. The JIT's own code memory goes through `ARMJIT_Compiler.cpp`'s libnx `Jit` path instead.

Exact diff:

````diff
diff --git a/melonDS/src/ARMJIT_Memory.cpp b/melonDS/src/ARMJIT_Memory.cpp
index 25770a6..23566d1 100644
--- a/melonDS/src/ARMJIT_Memory.cpp
+++ b/melonDS/src/ARMJIT_Memory.cpp
@@ -1015,6 +1015,15 @@ static bool ProbeSwitchExceptions(u8* addr)

 bool ARMJIT_Memory::SetUpSwitchFastMem() noexcept
 {
+#if defined(__SWITCH2__)
+    // kaiHEN's game-role policy blocks the code-memory syscalls below (the process is
+    // terminated outright, not given an error), so fast memory cannot be set up on
+    // Switch 2: the JIT runs with the DS's memory as a plain buffer and checked
+    // accesses, as in the failure path below. (The JIT code memory itself goes
+    // through libounce's Jit API instead, see ARMJIT_Compiler.cpp.)
+    fprintf(stderr, "[jit] fast memory: off (Switch 2: code-memory syscalls blocked)\n");
+    return false;
+#endif
     const Handle self = envGetOwnProcessHandle();
     virtmemLock();
     // While the address spaces are placed, the 512 MB below the program are kept out of
````

### 6.5 `melonDS/src/NDS.cpp`

In `NDS::RunFrame()`, under `__SWITCH2__`, JIT is used only if `EnableJIT && !JIT.JITCompiler.IsJitBroken()`. If `jitCreate` failed (e.g. not launched under kaiHEN), execution falls through to the existing interpreter path instead of jumping into a buffer that was never created. Switch 1/other platforms still use plain `if (EnableJIT)`.

Exact diff:

````diff
diff --git a/melonDS/src/NDS.cpp b/melonDS/src/NDS.cpp
index 215c742..c648aac 100644
--- a/melonDS/src/NDS.cpp
+++ b/melonDS/src/NDS.cpp
@@ -1089,7 +1089,13 @@ u32 NDS::RunFrame()
 u32 NDS::RunFrame()
 {
 #ifdef JIT_ENABLED
+#if defined(__SWITCH2__)
+    // jitCreate failed on Switch 2 (e.g. not launched under kaiHEN): run the
+    // interpreter rather than dispatching into a JIT buffer that was never made.
+    if (EnableJIT && !JIT.JITCompiler.IsJitBroken())
+#else
     if (EnableJIT)
+#endif
         return RunFrame<CPUExecuteMode::JIT>();
     else
 #endif
````

### 6.6 Supporting JIT changes elsewhere

- `frontend/main.cpp`: `jit.LiteralOptimizations = false;` under `__SWITCH2__` (described in Section 3.4 and included in its diff). This is a leftover diagnostic setting; it disables literal load optimizations for Switch 2 JIT games.
- `CMakeLists.txt` (Section 2.1): links `kaihen` under `SSR_SWITCH2` so the `jit*`/`kaihenJitPublishRanges` symbols are available.
- `frontend/switch_platform.cpp` already calls `SsrJitRelease()` in `Finish()` (line ~2237, not modified); with the Switch 2 implementation this calls `jitClose(&g_jit)` so code memory is returned before exiting/handoff.

### 6.7 JIT diagnostic log lines to expect

- `[jit] Switch 2 jitCreate (<size> bytes) calling...`
- `[jit] Switch 2 jitCreate (<size> bytes): 0x0`
- `[jit] staging base offset <n> (thunks <n>)`
- `[jit-diag] publish #<n> off=<offset> size=<size> rc=0x0` (first 60 publishes, or any offset >= 0x1C00000)
- `[jit] Switch 2 publish (<off>+<size>) failed: 0x...` followed by abort on fatal publish failure
- `[jit] fast memory: off (Switch 2: code-memory syscalls blocked)`
- `[jit] Switch 2 JIT closed: 0x0` on release

---

## 7. Complete file-by-file diff index

All 20 tracked files with changes (plus 3 untracked backups) are covered above. For convenience:

- Build/tooling: `CMakeLists.txt`, `tools/bw1/build_switch.sh`, `tools/bw2/build_switch.sh`, `tools/switch/build.sh`, `tools/switch/build_forwarder.sh`, `tools/switch/build_game.sh`.
- Frontend/platform: `frontend/dekoprobe.cpp`, `frontend/switch_forwarder.cpp`, `frontend/switch_platform.cpp`, `frontend/glcontext.cpp`, `frontend/main.cpp`, `gba/frontend/main.cpp`.
- JIT: `melonDS/src/ARMJIT_A64/ARMJIT_Compiler.cpp`, `melonDS/src/ARMJIT_A64/ARMJIT_Compiler.h`, `melonDS/src/ARMJIT_A64/ARMJIT_LoadStore.cpp`, `melonDS/src/ARMJIT_Memory.cpp`, `melonDS/src/NDS.cpp`.
- 3D: `melonDS/src/GPU3D_WideGpu.cpp`, `melonDS/src/GPU3D_WideGpu_Deko.cpp`, `melonDS/src/GPU3D_WideGpu_GL.cpp`, `frontend/glcontext.cpp`, `frontend/main.cpp`, `CMakeLists.txt`, `frontend/dekoprobe.cpp`.
- Untracked history snapshots: `gba/frontend/main-audio4-queue-backup.cpp`, `gba/frontend/main-audio5-ring-backup.cpp`, `gba/frontend/main-callback-backup.cpp` (do not add to build).

### Quick verification notes for the receiving developer

1. The exact upstream base is `d13ee949642113e8871d70e11a21832c0d170e0e`; use `git diff` on a checkout of that commit to verify every hunk in this document.
2. On Switch 2, expect these key logs on hardware:
   - JIT: `Switch 2 jitCreate (...) : 0x0`, `staging base offset ...`, `fast memory: off (Switch 2: code-memory syscalls blocked)`, publish diagnostics, and JIT running.
   - 3D: `[widegpu-diag] GL_VERSION=... RENDERER=...`, framebuffer status lines without `main/final framebuffer incomplete`, and wide-GPU GL worker thread placed on cores 1/2.
   - GBA audio: `[gba] sound: audren 48000 Hz, 6 x 1024 samples`, `[gba] audren voice 32917 Hz (game 32768 Hz)`, `[gba-audio] audren submits=... waits=... skips=... safety=... busy=.../6`; no SDL audio `[gba-audio] ring`/queue lines on Switch 2.
3. Switch 1 builds must continue to select `cmake/Switch.cmake`, link `deko3d`/`uam`, use `svcMapProcessCodeMemory` JIT memory, use the SW fastmem setup, and use SDL audio in the GBA player; none of those paths were removed, only guarded.
