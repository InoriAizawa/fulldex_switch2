#!/usr/bin/env bash
# Pull and configure the PC build prerequisites without putting any third-party
# programs in this repository.
#
#   bash tools/pc/setup_deps.sh [options]
#
# Options:
#   --target all|both|linux|windows|linux-arm64   which PC targets to prepare (default all;
#                                                  both = Linux x86_64 + Windows)
#   --deps-dir DIR                                dependency folder (default build-pc-deps)
#   --no-packages                                 skip installing system packages
#   --no-gba                                      skip fetching/overriding the GBA dependency
#
# Installs the host packages needed by tools/pc/build_all.sh, fetches the pinned
# mGBA checkout and widescreen patches into build-gba-work/ (ignored by git), and
# writes build-pc-deps/env.sh, which build_all.sh loads automatically. SDL2 and
# AppImage tooling are fetched by the build itself into build-pc-deps/.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
deps="${FULLDEX_PC_DEPS:-$root/build-pc-deps}"
install_packages=1
prepare_gba=1
target=all

usage() {
    echo "usage: $0 [--target all|both|linux|windows|linux-arm64] [--deps-dir DIR] [--no-packages] [--no-gba]"
}
while [ "$#" -gt 0 ]; do
    case "$1" in
        --target) target="${2:?--target needs all, both, linux, windows or linux-arm64}"; shift 2 ;;
        --deps-dir) deps="${2:?--deps-dir needs a path}"; shift 2 ;;
        --no-packages) install_packages=0; shift ;;
        --no-gba) prepare_gba=0; shift ;;
        -h|--help) awk 'NR > 1 && /^set -euo pipefail$/ { exit } NR > 1 { print }' "$0"; exit 0 ;;
        *) echo "Unknown argument: $1" >&2; usage >&2; exit 2 ;;
    esac
done
case "$target" in
    all|both|linux|windows|linux-arm64) ;;
    *) echo "--target must be all, both, linux, windows or linux-arm64" >&2; exit 2 ;;
esac
mkdir -p "$deps"
deps="$(cd "$deps" && pwd)"

say() { printf '\n== %s\n' "$*"; }
fail() { printf '\nerror: %s\n' "$*" >&2; exit 1; }
as_root() {
    if [ "$(id -u)" -eq 0 ]; then "$@"; else sudo "$@"; fi
}

want_linux=0; want_windows=0; want_arm=0
case "$target" in
    all) want_linux=1; want_windows=1; want_arm=1 ;;
    both) want_linux=1; want_windows=1 ;;
    linux) want_linux=1 ;;
    windows) want_windows=1 ;;
    linux-arm64) want_linux=1; want_arm=1 ;;
esac

if [ "$install_packages" = 1 ]; then
    if command -v apt-get >/dev/null 2>&1; then
        say "Installing host build packages (Debian/Ubuntu)"
        pkgs=(
            git build-essential cmake ninja-build pkg-config curl \
            python3 python3-pil file zip
        )
        if [ "$want_linux" = 1 ]; then
            pkgs+=(
                libsdl2-dev libpng-dev zlib1g-dev
                libx11-dev libxext-dev libxcursor-dev libxi-dev libxfixes-dev libxrandr-dev libxrender-dev libxss-dev
                libwayland-dev libxkbcommon-dev libdecor-0-dev
                libegl1-mesa-dev libgles2-mesa-dev libdrm-dev libgbm-dev
                libasound2-dev libpulse-dev libudev-dev zsync
            )
        fi
        if [ "$want_windows" = 1 ]; then
            pkgs+=(g++-mingw-w64-x86-64-posix glslang-tools libvulkan-dev)
        fi
        if [ "$want_arm" = 1 ]; then
            pkgs+=(g++-aarch64-linux-gnu patchelf libwayland-bin)
        fi
        as_root apt-get update
        as_root apt-get install -y "${pkgs[@]}"
    else
        cat >&2 <<'EOF'
No apt-get was found. Install these packages with your distribution's package manager:
  git, build-essential/gcc/g++, cmake, ninja, pkg-config, curl, python3, Pillow, file, zip
  Linux x86_64: SDL2 development files and X11/Wayland/EGL/DRM/ALSA/PulseAudio/libudev headers, zsync
  Windows cross-build: MinGW-w64 x86_64 posix toolchain (plus glslang-tools/libvulkan-dev for the optional 3DS add-on)
  Linux ARM64: aarch64-linux-gnu-g++, patchelf, libwayland-bin
EOF
    fi
fi

say "Checking host build tools"
missing=()
for tool in git cmake ninja pkg-config curl tar sha256sum readelf strip file zip; do
    command -v "$tool" >/dev/null 2>&1 || missing+=("$tool")
done
python3 -c 'import PIL' >/dev/null 2>&1 || missing+=("python3-pil")
if [ "$want_windows" = 1 ]; then
    command -v x86_64-w64-mingw32-g++-posix >/dev/null 2>&1 || missing+=("g++-mingw-w64-x86-64-posix")
fi
if [ "$want_linux" = 1 ]; then
    { pkg-config --exists sdl2 2>/dev/null || [ -f /usr/include/SDL2/SDL.h ]; } || missing+=("SDL2 development files (libsdl2-dev)")
    for header in X11/Xlib.h wayland-client.h EGL/egl.h alsa/asoundlib.h pulse/pulseaudio.h \
                  xkbcommon/xkbcommon.h gbm.h xf86drm.h libudev.h libdecor-0/libdecor.h; do
        [ -f "/usr/include/$header" ] || missing+=("header $header")
    done
    command -v zsyncmake >/dev/null 2>&1 || missing+=("zsyncmake (zsync)")
fi
if [ "$want_arm" = 1 ]; then
    for tool in aarch64-linux-gnu-g++ aarch64-linux-gnu-gcc aarch64-linux-gnu-readelf aarch64-linux-gnu-strip patchelf wayland-scanner; do
        command -v "$tool" >/dev/null 2>&1 || missing+=("$tool")
    done
fi
if [ "${#missing[@]}" != 0 ]; then
    echo "Missing prerequisites: ${missing[*]}" >&2
    echo "Run this script without --no-packages on Debian/Ubuntu, or install the packages above." >&2
    exit 1
fi

gba_work="${GBAW_WORK:-$root/build-gba-work}"
if [ "$prepare_gba" = 1 ]; then
    bash "$root/tools/gba/setup_deps.sh" --work "$gba_work"
    gba_work="$(cd "$gba_work" && pwd)"
fi

envfile="$deps/env.sh"
{
    echo "# Generated by tools/pc/setup_deps.sh"
    if [ "$prepare_gba" = 1 ]; then
        printf '[ "${GBAW_WORK+x}" ] || GBAW_WORK=%q\n' "$gba_work"
        echo 'export GBAW_WORK'
        printf '[ "${SSR_GBA_DIR+x}" ] || SSR_GBA_DIR=%q\n' "$root/gba"
        echo 'export SSR_GBA_DIR'
    fi
} > "$envfile"

say "Done"
echo "Environment written to $envfile"
echo "(tools/pc/build_all.sh loads build-pc-deps/env.sh automatically; for another folder set FULLDEX_PC_ENV=$envfile)"
echo "Now run (for example):"
echo "  tools/pc/build_all.sh linux   <your SoulSilver US.nds>"
echo "  tools/pc/build_all.sh windows <your SoulSilver US.nds>"
echo "  tools/pc/build_all.sh linux-arm64 <your SoulSilver US.nds>"
echo "  tools/pc/build_all.sh both    <your SoulSilver US.nds>"
echo "SDL2 and AppImage tooling are fetched automatically into build-pc-deps/ by the build."
