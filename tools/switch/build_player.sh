#!/usr/bin/env bash
# Build the FullDex playback-only 3DS player NRO (the universal Toronja Loader NRO
# with the FullDex patch in third_party/fulldex-3ds-player/fulldex-player.patch).
#
#   tools/switch/build_player.sh switch2
#
# Output: build-3ds-player/out/<target>/fulldex-3ds-player.nro
set -euo pipefail

target="${1:-}"
case "$target" in
    switch2) ;;
    *) echo "usage: $0 switch2" >&2; exit 2 ;;
esac

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
DEVKITPRO="${DEVKITPRO:-/opt/devkitpro}"
export DEVKITPRO
export PATH="$DEVKITPRO/tools/bin:$PATH"
work="${FULLDEX_3DS_PLAYER_WORK:-$root/build-3ds-player}"
mkdir -p "$work"
jobs="${FULLDEX_3DS_PLAYER_JOBS:-${SSR_JOBS:-3}}"
patch="$root/third_party/fulldex-3ds-player/fulldex-player.patch"
[ -s "$patch" ] || { echo "Missing player patch: $patch" >&2; exit 1; }

for tool in git make python3; do
    command -v "$tool" >/dev/null 2>&1 || { echo "$tool is not installed" >&2; exit 1; }
done

# Toronja Loader v0.2.1 (the pinned upstream source) and devkitPro's switch-glad
# (needed by the OpenGL renderer when it is not already in devkitPro's portlibs).
toronja_url="https://github.com/Olmectron/toronja-loader.git"
toronja_commit="4a05d3a6bda60c495b046b4d07947348bf5955a1"
glad_url="https://github.com/devkitPro/switch-glad.git"
glad_commit="b8d8d43ba72c7f362eb0379e104053b587be31f8"

ensure_commit() { # dir url commit label
    local dir="$1" url="$2" commit="$3" label="$4"
    if [ ! -d "$dir/.git" ]; then
        mkdir -p "$dir"
        git -C "$dir" init -q
        git -C "$dir" remote add origin "$url"
    fi
    if [ "$(git -C "$dir" rev-parse HEAD 2>/dev/null || true)" != "$commit" ]; then
        [ -z "$(git -C "$dir" status --porcelain)" ] || {
            echo "$label checkout has local changes; preserve them before changing revision: $dir" >&2
            exit 1
        }
        git -C "$dir" fetch -q --depth 1 --force "$url" "$commit" || {
            echo "Could not fetch $label at $commit from $url" >&2
            exit 1
        }
        git -C "$dir" checkout -q --detach "$commit"
    fi
}

if [ -n "${FULLDEX_3DS_PLAYER_SRC:-}" ]; then
    src="$FULLDEX_3DS_PLAYER_SRC"
    [ -d "$src/port/switch" ] || { echo "FULLDEX_3DS_PLAYER_SRC is not a Toronja Loader tree: $src" >&2; exit 1; }
    [ -f "$src/port/switch/fulldex_ui/ui_clean_font_data.h" ] || {
        echo "FULLDEX_3DS_PLAYER_SRC must already have fulldex-player.patch applied: $src" >&2
        exit 1
    }
else
    src="$work/toronja-loader"
    ensure_commit "$src" "$toronja_url" "$toronja_commit" "Toronja Loader"
    if ! git -C "$src" apply --reverse --check "$patch" >/dev/null 2>&1; then
        git -C "$src" apply --check "$patch" || {
            echo "Cannot apply the player patch without overwriting changes in $src" >&2
            exit 1
        }
        git -C "$src" apply --whitespace=nowarn "$patch"
    fi
fi

# Dependency folders for the player build. The patch makes build_switch.py honour
# THREEDS_NX_EXTRA_INCLUDE / THREEDS_NX_EXTRA_LIBDIR on both targets.
extra_inc="${THREEDS_NX_EXTRA_INCLUDE:-}"
extra_lib="${THREEDS_NX_EXTRA_LIBDIR:-}"
list_has() { # list relative-path
    local list="$1" rel="$2" d
    local IFS=:
    for d in $list; do
        if [ -f "$d/$rel" ]; then return 0; fi
    done
    return 1
}

deps="$work/deps"
if [ ! -f "$DEVKITPRO/portlibs/switch/include/glad/glad.h" ] || [ ! -f "$DEVKITPRO/portlibs/switch/lib/libglad.a" ]; then
    if ! list_has "$extra_inc" "glad/glad.h" || ! list_has "$extra_lib" "libglad.a"; then
        if [ ! -f "$deps/include/glad/glad.h" ] || [ ! -f "$deps/lib/libglad.a" ]; then
            glad_src="$work/switch-glad"
            ensure_commit "$glad_src" "$glad_url" "$glad_commit" "switch-glad"
            echo "Building switch-glad (needed for the player's OpenGL renderer)"
            make -C "$glad_src" -j"$jobs" lib/libglad.a >/dev/null
            mkdir -p "$deps/include/glad" "$deps/lib"
            if ! cmp -s "$glad_src/include/glad/glad.h" "$deps/include/glad/glad.h"; then
                cp -f "$glad_src/include/glad/glad.h" "$deps/include/glad/glad.h"
            fi
            if ! cmp -s "$glad_src/lib/libglad.a" "$deps/lib/libglad.a"; then
                cp -f "$glad_src/lib/libglad.a" "$deps/lib/libglad.a"
            fi
        fi
        extra_inc="$deps/include${extra_inc:+:$extra_inc}"
        extra_lib="$deps/lib${extra_lib:+:$extra_lib}"
    fi
fi
export THREEDS_NX_EXTRA_INCLUDE="$extra_inc"
export THREEDS_NX_EXTRA_LIBDIR="$extra_lib"

# FFmpeg's AAC decoder is a required player dependency: without it some 3DS
# games lose their AAC voices. Use devkitPro's switch-ffmpeg package or a
# build of it supplied through THREEDS_NX_EXTRA_INCLUDE/LIBDIR.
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
if [ "$target" = "switch2" ]; then
    ff_inc_list="$extra_inc:$DEVKITPRO/portlibs/switch2/include:$DEVKITPRO/libounce/include:$DEVKITPRO/portlibs/switch/include"
    ff_lib_list="$extra_lib:$DEVKITPRO/portlibs/switch2/lib:$DEVKITPRO/libounce/lib:$DEVKITPRO/portlibs/switch/lib"
else
    ff_inc_list="$extra_inc:$DEVKITPRO/portlibs/switch/include"
    ff_lib_list="$extra_lib:$DEVKITPRO/portlibs/switch/lib"
fi
ff_avcodec_h="$(find_in_list "$ff_inc_list" libavcodec/avcodec.h || true)"
ff_avutil_h="$(find_in_list "$ff_inc_list" libavutil/avutil.h || true)"
ff_avcodec_lib="$(find_in_list "$ff_lib_list" libavcodec.a || true)"
ff_avutil_lib="$(find_in_list "$ff_lib_list" libavutil.a || true)"
if [ -z "$ff_avcodec_h" ] || [ -z "$ff_avutil_h" ] || [ -z "$ff_avcodec_lib" ] || [ -z "$ff_avutil_lib" ]; then
    echo "Switch FFmpeg is required to build the FullDex 3DS player (AAC audio decoder)." >&2
    echo "Install devkitPro's switch-ffmpeg package:" >&2
    echo "  sudo dkp-pacman -S switch-ffmpeg" >&2
    echo "or set THREEDS_NX_EXTRA_INCLUDE and THREEDS_NX_EXTRA_LIBDIR to a Switch FFmpeg build." >&2
    exit 1
fi
ff_nm="$DEVKITPRO/devkitA64/bin/aarch64-none-elf-nm"
[ -x "$ff_nm" ] || { echo "Missing devkitA64 nm: $ff_nm" >&2; exit 1; }
if ! "$ff_nm" -g --defined-only "$ff_avcodec_lib" 2>/dev/null | grep ' ff_aac_decoder$' >/dev/null; then
    echo "The Switch FFmpeg libavcodec.a at $ff_avcodec_lib has no AAC decoder (ff_aac_decoder)." >&2
    echo "Install devkitPro's switch-ffmpeg package or provide a full FFmpeg build." >&2
    exit 1
fi

if [ "$target" = "switch2" ]; then
    uam2="${THREEDS_NX_UAM2:-${SSR_UAM:-}}"
    if [ -z "$uam2" ] && command -v uam2 >/dev/null 2>&1; then
        uam2="$(command -v uam2)"
    fi
    [ -n "$uam2" ] || {
        echo "Switch 2 player needs uam2: set SSR_UAM/THREEDS_NX_UAM2 to the uam2 compiler executable" >&2
        exit 1
    }
    case "$uam2" in
        */*) [ -x "$uam2" ] || { echo "uam2 is not executable: $uam2" >&2; exit 1; } ;;
    esac
    export THREEDS_NX_UAM2="$uam2"
fi

echo "Building the FullDex 3DS player ($target) from $src"
python3 -u "$src/tools/switch/build_switch.py" --universal --target "$target" --backend both \
    --no-shaders --jobs "$jobs" --work "$work/objects"

nro="$work/objects/universal/universal.nro"
[ "$target" = "switch2" ] && nro="$work/objects/switch2/universal/universal.nro"
[ -s "$nro" ] || { echo "the player build finished but $nro was not made" >&2; exit 1; }
out="$work/out/$target"
mkdir -p "$out"
cp -f "$nro" "$out/fulldex-3ds-player.nro"
echo "Built FullDex 3DS player: $out/fulldex-3ds-player.nro"
