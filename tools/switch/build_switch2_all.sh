#!/usr/bin/env bash
# ROM-free all-games Switch 2 release using the libounce Switch 2 devkit, kaiHEN,
# drako3d and uam2. Use tools/switch2/build.sh as the entry point; see
# tools/switch2/README.md and docs/DEVELOPING.md for prerequisites.
#
# The easiest setup is `bash tools/switch2/setup_deps.sh`, which builds the
# pinned dependencies into build-switch2-deps/ and writes env.sh for build.sh.
# Environment (standard installed paths are used when these are not set):
#   DEVKITPRO         devkitPro root (default /opt/devkitpro). It must contain
#                     libounce/cmake/Switch2.cmake, portlibs/switch2 (OunceVK) and
#                     portlibs/switch (SDL2, libcurl, zlib).
#   SSR_UAM           uam2 shader compiler executable or wrapper.
#   SSR_DEKO3D_LIB    Switch 2 drako3d library (libdrako3d.a).
#   SSR_DRAKO_INCLUDE directory containing drako3d.h.
# Optional:
#   SSR_JOBS          parallel build jobs (default 5)
#   GBAW_WORK         GBA source/work folder (default ./build-gba-work)
#   SSR_GBA_DIR       GBA player source (default ./gba)
#   SSR_POKEMON_HUB   ON (default) or OFF
#   SSR_3DS_TRANSLATOR ON (default) or OFF
#   SSR_DRAKO3D_LICENSE drako3d LICENSE file for the release zip (defaults to
#                     SSR_DRAKO_INCLUDE/../LICENSE or ../drako3d/LICENSE)
set -euo pipefail
cd "$(dirname "$0")/../.."
root="$PWD"
export DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export PATH="$DEVKITPRO/tools/bin:$PATH"
export SSR_SWITCH2=1
export SSR_POKEMON_HUB="${SSR_POKEMON_HUB:-ON}"
export SSR_GBA_DIR="${SSR_GBA_DIR:-$root/gba}"
export SSR_3DS_TRANSLATOR="${SSR_3DS_TRANSLATOR:-ON}"
export GBAW_WORK="${GBAW_WORK:-$root/build-gba-work}"
export SSR_JOBS="${SSR_JOBS:-5}"

if [ -z "${SSR_UAM:-}" ]; then
    if command -v uam2 >/dev/null 2>&1; then
        SSR_UAM="$(command -v uam2)"
    else
        SSR_UAM="$DEVKITPRO/tools/bin/uam2"
    fi
fi
export SSR_UAM
export SSR_DEKO3D_LIB="${SSR_DEKO3D_LIB:-$DEVKITPRO/libounce/lib/libdrako3d.a}"
export SSR_DRAKO_INCLUDE="${SSR_DRAKO_INCLUDE:-$DEVKITPRO/libounce/include}"
for path in "$SSR_UAM" "$SSR_DEKO3D_LIB" "$SSR_DRAKO_INCLUDE/drako3d.h"; do
    test -s "$path" || {
        echo "Missing $path." >&2
        echo "Run 'bash tools/switch2/setup_deps.sh' first, or set SSR_UAM, SSR_DEKO3D_LIB and SSR_DRAKO_INCLUDE to the uam2 compiler, libdrako3d.a and drako3d include folder; see tools/switch2/README.md." >&2
        exit 1
    }
done

if [ ! -d "$GBAW_WORK/mgba/.git" ]; then
    git init -q "$GBAW_WORK/mgba"
    git -C "$GBAW_WORK/mgba" fetch --depth 1 https://github.com/mgba-emu/mgba.git "$(cat gba/patches/mgba.commit)"
    git -C "$GBAW_WORK/mgba" checkout -q FETCH_HEAD
    git -C "$GBAW_WORK/mgba" apply "$root/gba/patches/mgba-wide.patch"
fi
mkdir -p "$GBAW_WORK/build/patches"
cp gba/wide-patches/* "$GBAW_WORK/build/patches/"

exec bash tools/switch/build_game.sh all "$@"
