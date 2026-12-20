#!/usr/bin/env bash
# Build the ROM-free all-games Switch 2 release using libounce/kaiHEN.
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$root"
# setup_deps.sh writes the dependency paths here; user-provided variables win.
envfile="${FULLDEX_SWITCH2_ENV:-${FULLDEX_SWITCH2_DEPS:-$root/build-switch2-deps}/env.sh}"
if [ -f "$envfile" ]; then
    # shellcheck disable=SC1090
    . "$envfile"
fi
export SSR_SWITCH2=1
exec bash tools/switch/build_switch2_all.sh "$@"
