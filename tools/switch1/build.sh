#!/usr/bin/env bash
# Build the ROM-free all-games Switch 1 release using devkitPro/libnx.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$root"
# setup_deps.sh writes the dependency paths here; user-provided variables win.
envfile="${FULLDEX_SWITCH1_ENV:-${FULLDEX_SWITCH1_DEPS:-$root/build-switch1-deps}/env.sh}"
if [ -f "$envfile" ]; then
    # shellcheck disable=SC1090
    . "$envfile"
fi
export SSR_SWITCH2=0
export SSR_POKEMON_HUB="${SSR_POKEMON_HUB:-ON}"
export SSR_GBA_DIR="${SSR_GBA_DIR:-$root/gba}"
export GBAW_WORK="${GBAW_WORK:-$root/build-gba-work}"
export SSR_JOBS="${SSR_JOBS:-5}"

if [ ! -d "$GBAW_WORK/mgba/.git" ]; then
    git init -q "$GBAW_WORK/mgba"
    git -C "$GBAW_WORK/mgba" fetch --depth 1 https://github.com/mgba-emu/mgba.git "$(cat gba/patches/mgba.commit)"
    git -C "$GBAW_WORK/mgba" checkout -q FETCH_HEAD
    git -C "$GBAW_WORK/mgba" apply "$root/gba/patches/mgba-wide.patch"
fi
mkdir -p "$GBAW_WORK/build/patches"
cp gba/wide-patches/* "$GBAW_WORK/build/patches/"

exec bash tools/switch/build_game.sh all "$@"
