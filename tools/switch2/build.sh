#!/usr/bin/env bash
# Build the ROM-free all-games Switch 2 release using libounce/kaiHEN.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$root"
export SSR_SWITCH2=1
exec bash tools/switch/build_switch2_all.sh "$@"
