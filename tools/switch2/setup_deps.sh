#!/usr/bin/env bash
# Pull, build and configure the Switch 2 build prerequisites without putting any
# third-party programs in this repository.
#
#   bash tools/switch2/setup_deps.sh [--jobs N] [--deps-dir DIR] [--no-packages] [--no-gba]
#
# Everything is placed in build-switch2-deps/ (ignored by git):
#   prefix/bin/uam2, prefix/bin/drakodef, prefix/bin/drakomme
#   drako3d/include/drako3d.h, drako3d/lib/libdrako3d.a, drako3d/LICENSE
#   env.sh  -- sourced automatically by tools/switch2/build.sh
# The shared GBA dependency (pinned mGBA + widescreen patches) is fetched into
# build-gba-work/ unless --no-gba is given.
#
# --no-packages skips installing system/devkitPro packages and only builds the
# dependencies from source (for a machine where the packages are already there).
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
deps="${FULLDEX_SWITCH2_DEPS:-$root/build-switch2-deps}"
jobs="${SSR_JOBS:-3}"
install_packages=1
prepare_gba=1

while [ "$#" -gt 0 ]; do
    case "$1" in
        --jobs) jobs="${2:?--jobs needs a number}"; shift 2 ;;
        --deps-dir) deps="${2:?--deps-dir needs a path}"; shift 2 ;;
        --no-packages) install_packages=0; shift ;;
        --no-gba) prepare_gba=0; shift ;;
        -h|--help) awk 'NR > 1 && /^set -euo pipefail$/ { exit } NR > 1 { print }' "$0"; exit 0 ;;
        *) echo "Unknown argument: $1" >&2; exit 2 ;;
    esac
done
mkdir -p "$deps"
deps="$(cd "$deps" && pwd)"
DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITPRO
export PATH="$DEVKITPRO/tools/bin:$PATH"

say() { printf '\n== %s\n' "$*"; }
fail() { printf '\nerror: %s\n' "$*" >&2; exit 1; }
as_root() {
    if [ "$(id -u)" -eq 0 ]; then "$@"; else sudo "$@"; fi
}

# Pinned upstream revisions (keep these aligned with the tested builds).
ounce_devkit_url="https://github.com/ouncebrew/ounce-devkit.git"
ounce_devkit_commit="707bcc9f2ce4042bd34eff03b6d3f7eb2670aa2b"
drakotools_url="https://github.com/ouncebrew/drakotools.git"
drakotools_commit="6569f54518b6cea88ef59c1b9486b3d163d31313"
drako3d_url="https://github.com/ouncebrew/drako3d.git"
drako3d_commit="7ee3311e7ae37d00ce0a40429d74455b90400a3a"
uam2_url="https://github.com/ouncebrew/uam2.git"
uam2_commit="57adc81037550ed5c03bf31610fcfe2cc5db74f6"

ensure_commit() { # dir url commit label
    local dir="$1" url="$2" commit="$3" label="$4"
    if [ ! -d "$dir/.git" ]; then
        mkdir -p "$dir"
        git -C "$dir" init -q
        git -C "$dir" remote add origin "$url"
    fi
    if [ "$(git -C "$dir" rev-parse HEAD 2>/dev/null || true)" != "$commit" ]; then
        git -C "$dir" fetch -q --depth 1 --force "$url" "$commit" || \
            fail "Could not fetch $label at $commit from $url"
        git -C "$dir" checkout -q --force --detach "$commit"
    fi
    if [ "$label" = "drako3d" ] && [ "$(git -C "$dir" rev-parse HEAD)" != "$drako3d_commit" ]; then
        fail "drako3d is not at the pinned 0.5.1 commit"
    fi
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

# 1. System prerequisites: devkitPro Switch packages, ounce-devkit, and the host
#    tools needed to build drakotools/drako3d/uam2 from source.
if [ "$install_packages" = 1 ]; then
    say "Installing devkitPro / Switch packages"
    if command -v dkp-pacman >/dev/null 2>&1; then
        as_root dkp-pacman -Syu --noconfirm
        as_root dkp-pacman -S --needed --noconfirm \
            switch-dev switch-sdl2 switch-curl switch-zlib switch-mesa switch-glad switch-ffmpeg
    else
        cat >&2 <<'EOF'
dkp-pacman is not installed. Install devkitPro pacman from
  https://devkitpro.org/wiki/devkitPro_pacman
(or use devkitPro's devkita64 image and expose /opt/devkitpro), then rerun this script.
EOF
        exit 1
    fi

    say "Installing ounce-devkit (libounce, libkaihen, OunceVK)"
    ensure_commit "$deps/ounce-devkit" "$ounce_devkit_url" "$ounce_devkit_commit" "ounce-devkit"
    (cd "$deps/ounce-devkit" && sh install.sh)

    if command -v apt-get >/dev/null 2>&1; then
        say "Installing host build packages (Debian/Ubuntu)"
        as_root apt-get update
        as_root apt-get install -y \
            git build-essential cmake ninja-build meson pkg-config \
            python3 python3-pip python3-venv python3-mako flex bison rustc cargo \
            libclang-dev bindgen cbindgen spirv-tools zlib1g-dev libzstd-dev \
            libdrm-dev libexpat1-dev
    fi
fi

# 2. Verify the devkitPro configuration before spending time building uam2.
say "Checking devkitPro Switch 2 prerequisites"
missing=0
for f in \
    "$DEVKITPRO/libounce/cmake/Switch2.cmake" \
    "$DEVKITPRO/portlibs/switch2/bin/aarch64-none-elf-pkg-config" \
    "$DEVKITPRO/portlibs/switch2/lib/libkaihen.a" \
    "$DEVKITPRO/portlibs/switch2/lib/libEGL.a" \
    "$DEVKITPRO/portlibs/switch/lib/libSDL2.a" \
    "$DEVKITPRO/portlibs/switch/lib/libcurl.a" \
    "$DEVKITPRO/portlibs/switch/lib/libz.a"; do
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
fi
if [ "$missing" != 0 ]; then
    cat >&2 <<'EOF'
Install the devkitPro Switch packages and ounce-devkit first:
  sudo dkp-pacman -Syu
  sudo dkp-pacman -S switch-dev switch-sdl2 switch-curl switch-zlib switch-mesa switch-glad switch-ffmpeg
  git clone https://github.com/ouncebrew/ounce-devkit
  (cd ounce-devkit && sh install.sh)
or rerun this script without --no-packages (requires sudo).
EOF
    exit 1
fi

# 3. Verify host build tools for drakotools/uam2.
say "Checking host build tools"
missing_host=()
for tool in git make ninja python3 flex bison rustc cargo bindgen cbindgen pkg-config; do
    command -v "$tool" >/dev/null 2>&1 || missing_host+=("$tool")
done
python3 -c 'import mako' >/dev/null 2>&1 || missing_host+=("python3-mako")
# uam2 needs Meson >= 1.7; distro packages on some LTS releases are older, so use
# a local venv with a current Meson when the system one is missing or too old.
meson_ok() {
    command -v meson >/dev/null 2>&1 &&
        [ "$(printf '%s\n' 1.7 "$(meson --version 2>/dev/null | head -1)" | sort -V | head -1)" = "1.7" ]
}
if ! meson_ok && [ "$install_packages" = 1 ] && command -v python3 >/dev/null 2>&1; then
    python3 -m venv "$deps/venv" >/dev/null 2>&1 || true
    if [ -x "$deps/venv/bin/pip" ]; then
        "$deps/venv/bin/pip" install -q 'meson>=1.7' && export PATH="$deps/venv/bin:$PATH"
    fi
fi
if [ "${#missing_host[@]}" != 0 ] || ! meson_ok; then
    [ "${#missing_host[@]}" = 0 ] || echo "Missing host tools: ${missing_host[*]}" >&2
    meson_ok || echo "Missing or too old Meson (need >= 1.7)" >&2
    cat >&2 <<'EOF'
On Debian/Ubuntu install them with:
  sudo apt-get install -y git build-essential cmake ninja-build meson pkg-config \
    python3 python3-pip python3-venv python3-mako flex bison rustc cargo \
    libclang-dev bindgen cbindgen spirv-tools zlib1g-dev libzstd-dev \
    libdrm-dev libexpat1-dev
If the distro Meson is older than 1.7:
  python3 -m venv ~/.local/meson-venv && ~/.local/meson-venv/bin/pip install 'meson>=1.7'
  export PATH="$HOME/.local/meson-venv/bin:$PATH"
or rerun this script without --no-packages.
EOF
    exit 1
fi

# 4. drakotools (drakodef, drakomme) and drako3d 0.5.1, built into the deps folder.
prefix="$deps/prefix"
setup_meson() { # src build
    local src="$1" build="$2"
    if [ -f "$build/meson-private/coredata.dat" ]; then
        meson setup --reconfigure "$build" "$src"
    else
        meson setup "$build" "$src" --prefix="$prefix"
    fi
}

say "Building drakotools"
ensure_commit "$deps/drakotools" "$drakotools_url" "$drakotools_commit" "drakotools"
setup_meson "$deps/drakotools" "$deps/drakotools-build"
ninja -C "$deps/drakotools-build" -j "$jobs" install
export PATH="$prefix/bin:$PATH"
command -v drakodef >/dev/null 2>&1 || fail "drakodef was not installed into $prefix/bin"
command -v drakomme >/dev/null 2>&1 || fail "drakomme was not installed into $prefix/bin"

say "Building drako3d 0.5.1"
ensure_commit "$deps/drako3d" "$drako3d_url" "$drako3d_commit" "drako3d"
make -C "$deps/drako3d" -j "$jobs" lib/libdrako3d.a
[ -s "$deps/drako3d/lib/libdrako3d.a" ] || fail "drako3d did not produce lib/libdrako3d.a"
[ -f "$deps/drako3d/include/drako3d.h" ] || fail "drako3d has no include/drako3d.h"
[ -f "$deps/drako3d/LICENSE" ] || fail "drako3d has no LICENSE"

say "Building uam2"
ensure_commit "$deps/uam2" "$uam2_url" "$uam2_commit" "uam2"
setup_meson "$deps/uam2" "$deps/uam2-build"
ninja -C "$deps/uam2-build" -j "$jobs"
ninja -C "$deps/uam2-build" install
[ -x "$prefix/bin/uam2" ] || fail "uam2 was not installed into $prefix/bin"

# 5. The shared GBA dependency, then the environment file loaded automatically
#    by tools/switch2/build.sh.
gba_work="${GBAW_WORK:-$root/build-gba-work}"
if [ "$prepare_gba" = 1 ]; then
    bash "$root/tools/gba/setup_deps.sh" --work "$gba_work"
    gba_work="$(cd "$gba_work" && pwd)"
fi
envfile="$deps/env.sh"
{
    echo "# Generated by tools/switch2/setup_deps.sh"
    printf '[ -n "${DEVKITPRO:-}" ] || DEVKITPRO=%q\n' "$DEVKITPRO"
    echo 'export DEVKITPRO'
    if [ "$prepare_gba" = 1 ]; then
        printf '[ "${GBAW_WORK+x}" ] || GBAW_WORK=%q\n' "$gba_work"
        echo 'export GBAW_WORK'
    fi
    printf '[ -n "${SSR_UAM:-}" ] || SSR_UAM=%q\n' "$prefix/bin/uam2"
    echo 'export SSR_UAM'
    printf '[ -n "${SSR_DEKO3D_LIB:-}" ] || SSR_DEKO3D_LIB=%q\n' "$deps/drako3d/lib/libdrako3d.a"
    echo 'export SSR_DEKO3D_LIB'
    printf '[ -n "${SSR_DRAKO_INCLUDE:-}" ] || SSR_DRAKO_INCLUDE=%q\n' "$deps/drako3d/include"
    echo 'export SSR_DRAKO_INCLUDE'
    printf '[ -n "${SSR_DRAKO3D_LICENSE:-}" ] || SSR_DRAKO3D_LICENSE=%q\n' "$deps/drako3d/LICENSE"
    echo 'export SSR_DRAKO3D_LICENSE'
    if [ -n "${THREEDS_NX_EXTRA_INCLUDE:-}" ]; then
        printf 'export THREEDS_NX_EXTRA_INCLUDE=%q\n' "$THREEDS_NX_EXTRA_INCLUDE"
    fi
    if [ -n "${THREEDS_NX_EXTRA_LIBDIR:-}" ]; then
        printf 'export THREEDS_NX_EXTRA_LIBDIR=%q\n' "$THREEDS_NX_EXTRA_LIBDIR"
    fi
} > "$envfile"

say "Done"
echo "Environment written to $envfile"
echo "Now run:"
echo "  bash tools/switch2/build.sh"
echo "(tools/switch2/build.sh loads build-switch2-deps/env.sh automatically; for another folder set FULLDEX_SWITCH2_ENV=$envfile)"
