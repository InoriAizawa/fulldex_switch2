#!/usr/bin/env bash
# Generate the all-games release tables from checked-in addresses, without a ROM.
# Optional argument: output directory (default: build-gen-tables).
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
out="${1:-$root/build-gen-tables}"
mkdir -p "$root/build-release-table-work"
work="$(mktemp -d "$root/build-release-table-work/layout.XXXXXXXX")"
# recomp.py recreates its output directory. This path was just created for
# this invocation, so it cannot contain an existing build or user data.
trap 'rm -rf -- "$work"' EXIT
python3 "$root/tools/recomp.py" --addresses-only --layout "$root/layouts/soulsilver-us.json" "$root/melonDS/src" "$work"
python3 "$root/tools/apps.py" --layout "$root/layouts/soulsilver-us.json" "$work"
python3 "$root/tools/soulsilver/tables_only.py" "$work" "$out"
