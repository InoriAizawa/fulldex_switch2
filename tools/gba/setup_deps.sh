#!/usr/bin/env bash
# Fetch the pinned mGBA source and copy the GBA widescreen patches into an
# ignored work folder without putting any third-party programs in this
# repository.
#
#   bash tools/gba/setup_deps.sh [--work DIR]
#
# Default work folder: $GBAW_WORK, or build-gba-work/ in the repository.
# The layout is what gba/CMakeLists.txt and the platform builds expect:
#   DIR/mgba/            mGBA at gba/patches/mgba.commit with mgba-wide.patch
#   DIR/build/patches/   the files from gba/wide-patches/
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
work="${GBAW_WORK:-$root/build-gba-work}"

while [ "$#" -gt 0 ]; do
    case "$1" in
        --work) work="${2:?--work needs a path}"; shift 2 ;;
        -h|--help) awk 'NR > 1 && /^set -euo pipefail$/ { exit } NR > 1 { print }' "$0"; exit 0 ;;
        *) echo "Unknown argument: $1" >&2; exit 2 ;;
    esac
done

say() { printf '\n== %s\n' "$*"; }
fail() { printf '\nerror: %s\n' "$*" >&2; exit 1; }

command -v git >/dev/null 2>&1 || fail "git is not installed"
[ -f "$root/gba/patches/mgba.commit" ] || fail "gba/patches/mgba.commit is missing"
[ -f "$root/gba/patches/mgba-wide.patch" ] || fail "gba/patches/mgba-wide.patch is missing"
mkdir -p "$work"
work="$(cd "$work" && pwd)"
commit="$(tr -d '[:space:]' < "$root/gba/patches/mgba.commit")"
[ -n "$commit" ] || fail "gba/patches/mgba.commit is empty"
src="$work/mgba"
patch="$root/gba/patches/mgba-wide.patch"

say "Preparing GBA dependency in $work"
if [ ! -d "$src/.git" ]; then
    if [ -d "$src" ] && [ -n "$(ls -A "$src" 2>/dev/null)" ]; then
        fail "$src exists but is not an mGBA git checkout; move it aside or choose another GBAW_WORK/--work folder"
    fi
    mkdir -p "$src"
    git -C "$src" init -q
    git -C "$src" remote add origin https://github.com/mgba-emu/mgba.git
    git -C "$src" fetch -q --depth 1 origin "$commit" || fail "could not fetch mGBA at $commit"
    git -C "$src" checkout -q --force FETCH_HEAD
else
    head="$(git -C "$src" rev-parse HEAD 2>/dev/null || true)"
    [ "$head" = "$commit" ] || fail "$src is at ${head:-an unknown revision}, expected mGBA $commit; move it aside or choose another GBAW_WORK/--work folder"
fi
if ! git -C "$src" apply --reverse --check "$patch" >/dev/null 2>&1; then
    git -C "$src" apply "$patch" || fail "could not apply $patch in $src"
fi
mkdir -p "$work/build/patches"
cp -f "$root/gba/wide-patches/"* "$work/build/patches/"
echo "mGBA: $src"
echo "Widescreen patches: $work/build/patches"
