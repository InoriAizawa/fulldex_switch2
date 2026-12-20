#!/usr/bin/env bash
# Pull and configure the Switch 1 build prerequisites without putting any
# third-party programs in this repository.
#
#   bash tools/switch1/setup_deps.sh [--deps-dir DIR] [--no-packages]
#
# Installs devkitPro's Switch 1 packages (switch-dev, switch-sdl2, switch-curl,
# switch-zlib, switch-mesa, switch-glad, switch-ffmpeg) and the host build tools,
# fetches the pinned mGBA checkout/widescreen patches into build-gba-work/, and
# writes build-switch1-deps/env.sh (loaded automatically by tools/switch1/build.sh).
# Toronja Loader and switch-glad (when absent) are fetched by the player build
# itself into ignored build folders.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
deps="${FULLDEX_SWITCH1_DEPS:-$root/build-switch1-deps}"
DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITPRO
export PATH="$DEVKITPRO/tools/bin:$PATH"
install_packages=1

usage() {
    echo "usage: $0 [--deps-dir DIR] [--no-packages]"
}
while [ "$#" -gt 0 ]; do
    case "$1" in
        --deps-dir) deps="${2:?--deps-dir needs a path}"; shift 2 ;;
        --no-packages) install_packages=0; shift ;;
        -h|--help) awk 'NR > 1 && /^set -euo pipefail$/ { exit } NR > 1 { print }' "$0"; exit 0 ;;
        *) echo "Unknown argument: $1" >&2; usage >&2; exit 2 ;;
    esac
done
mkdir -p "$deps"
deps="$(cd "$deps" && pwd)"

say() { printf '\n== %s\n' "$*"; }
fail() { printf '\nerror: %s\n' "$*" >&2; exit 1; }
as_root() {
    if [ "$(id -u)" -eq 0 ]; then "$@"; else sudo "$@"; fi
}
find_in_list() { # colon-separated-dirs relative-path
    local list="$1" rel="$2" d
    local IFS=:
    for d in $list; do
        if [ -n "$d" ] && [ -f "$d/$rel" ]; then
            printf '%s\n' "$d/$rel"
            return 0
        fi
    done
    return 1
}

if [ "$install_packages" = 1 ]; then
    say "Installing devkitPro Switch 1 packages"
    command -v dkp-pacman >/dev/null 2>&1 || {
        cat >&2 <<'EOF'
dkp-pacman is not installed. Install devkitPro pacman from
  https://devkitpro.org/wiki/devkitPro_pacman
then rerun this script.
EOF
        exit 1
    }
    as_root dkp-pacman -Syu --noconfirm
    as_root dkp-pacman -S --needed --noconfirm \
        switch-dev switch-sdl2 switch-curl switch-zlib switch-mesa switch-glad switch-ffmpeg
    if command -v apt-get >/dev/null 2>&1; then
        say "Installing host build packages (Debian/Ubuntu)"
        as_root apt-get update
        as_root apt-get install -y \
            git build-essential cmake ninja-build pkg-config python3 python3-pil
    else
        cat >&2 <<'EOF'
No apt-get was found. Install the host build tools with your package manager:
  Git, build-essential/gcc/g++, CMake, Ninja, pkg-config, Python 3 with Pillow
EOF
    fi
fi

say "Checking devkitPro Switch 1 prerequisites"
missing=0
for f in \
    "$DEVKITPRO/cmake/Switch.cmake" \
    "$DEVKITPRO/devkitA64/bin/aarch64-none-elf-g++" \
    "$DEVKITPRO/libnx/lib/libdeko3d.a" \
    "$DEVKITPRO/portlibs/switch/lib/libSDL2.a" \
    "$DEVKITPRO/portlibs/switch/lib/libcurl.a" \
    "$DEVKITPRO/portlibs/switch/lib/libz.a" \
    "$DEVKITPRO/portlibs/switch/lib/libEGL.a"; do
    [ -f "$f" ] || { echo "  missing: $f" >&2; missing=1; }
done
ff_inc="$DEVKITPRO/portlibs/switch/include"
ff_lib="$DEVKITPRO/portlibs/switch/lib"
ff_avcodec_h="$(find_in_list "${THREEDS_NX_EXTRA_INCLUDE:-}:$ff_inc" libavcodec/avcodec.h || true)"
ff_avutil_h="$(find_in_list "${THREEDS_NX_EXTRA_INCLUDE:-}:$ff_inc" libavutil/avutil.h || true)"
ff_avcodec_lib="$(find_in_list "${THREEDS_NX_EXTRA_LIBDIR:-}:$ff_lib" libavcodec.a || true)"
ff_avutil_lib="$(find_in_list "${THREEDS_NX_EXTRA_LIBDIR:-}:$ff_lib" libavutil.a || true)"
if [ -z "$ff_avcodec_h" ] || [ -z "$ff_avutil_h" ] || [ -z "$ff_avcodec_lib" ] || [ -z "$ff_avutil_lib" ]; then
    echo "  missing: Switch FFmpeg (switch-ffmpeg): libavcodec/libavutil headers and libraries" >&2
    missing=1
else
    nm="$DEVKITPRO/devkitA64/bin/aarch64-none-elf-nm"
    if [ ! -x "$nm" ] || ! "$nm" -g --defined-only "$ff_avcodec_lib" 2>/dev/null | grep ' ff_aac_decoder$' >/dev/null; then
        echo "  missing: ff_aac_decoder in $ff_avcodec_lib (install switch-ffmpeg)" >&2
        missing=1
    fi
fi
if [ "$missing" != 0 ]; then
    cat >&2 <<'EOF'
Install the devkitPro Switch packages first:
  sudo dkp-pacman -Syu
  sudo dkp-pacman -S switch-dev switch-sdl2 switch-curl switch-zlib switch-mesa switch-glad switch-ffmpeg
or rerun this script without --no-packages.
EOF
    exit 1
fi

say "Checking host build tools"
missing_host=()
for tool in git make g++ cmake ninja python3 pkg-config; do
    command -v "$tool" >/dev/null 2>&1 || missing_host+=("$tool")
done
python3 -c 'import PIL' >/dev/null 2>&1 || missing_host+=("python3-pil")
if [ "${#missing_host[@]}" != 0 ]; then
    echo "Missing host tools: ${missing_host[*]}" >&2
    cat >&2 <<'EOF'
On Debian/Ubuntu install them with:
  sudo apt-get install -y git build-essential cmake ninja-build pkg-config python3 python3-pil
or rerun this script without --no-packages.
EOF
    exit 1
fi

gba_work="${GBAW_WORK:-$root/build-gba-work}"
bash "$root/tools/gba/setup_deps.sh" --work "$gba_work"
gba_work="$(cd "$gba_work" && pwd)"

envfile="$deps/env.sh"
{
    echo "# Generated by tools/switch1/setup_deps.sh"
    printf '[ -n "${DEVKITPRO:-}" ] || DEVKITPRO=%q\n' "$DEVKITPRO"
    echo 'export DEVKITPRO'
    printf '[ "${GBAW_WORK+x}" ] || GBAW_WORK=%q\n' "$gba_work"
    echo 'export GBAW_WORK'
    if [ -n "${THREEDS_NX_EXTRA_INCLUDE:-}" ]; then
        printf 'export THREEDS_NX_EXTRA_INCLUDE=%q\n' "$THREEDS_NX_EXTRA_INCLUDE"
    fi
    if [ -n "${THREEDS_NX_EXTRA_LIBDIR:-}" ]; then
        printf 'export THREEDS_NX_EXTRA_LIBDIR=%q\n' "$THREEDS_NX_EXTRA_LIBDIR"
    fi
} > "$envfile"

say "Done"
echo "Environment written to $envfile"
echo "(tools/switch1/build.sh loads build-switch1-deps/env.sh automatically; for another folder set FULLDEX_SWITCH1_ENV=$envfile)"
echo "Now run:"
echo "  bash tools/switch1/build.sh"
