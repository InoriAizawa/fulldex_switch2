#!/usr/bin/env bash
# Pull and configure the Android build prerequisites without putting any
# third-party programs in this repository.
#
#   bash tools/android/setup_deps.sh [--sdk-dir DIR] [--deps-dir DIR] [--no-packages] [--no-gba]
#
# Installs host build packages (Debian/Ubuntu), downloads Android command-line
# tools, installs platform 34, build-tools 34.0.0 and NDK 27.2.12479018 into
# $ANDROID_SDK (default ~/android-sdk), fetches the pinned mGBA checkout and
# widescreen patches into build-gba-work/, and writes build-android-deps/env.sh
# (loaded automatically by tools/android/build_all.sh). SDL2 source is fetched
# later by the build into build-android-deps/.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
deps="${FULLDEX_ANDROID_DEPS:-$root/build-android-deps}"
sdk="${ANDROID_SDK:-$HOME/android-sdk}"
install_packages=1
prepare_gba=1

usage() {
    echo "usage: $0 [--sdk-dir DIR] [--deps-dir DIR] [--no-packages] [--no-gba]"
}
while [ "$#" -gt 0 ]; do
    case "$1" in
        --sdk-dir) sdk="${2:?--sdk-dir needs a path}"; shift 2 ;;
        --deps-dir) deps="${2:?--deps-dir needs a path}"; shift 2 ;;
        --no-packages) install_packages=0; shift ;;
        --no-gba) prepare_gba=0; shift ;;
        -h|--help) awk 'NR > 1 && /^set -euo pipefail$/ { exit } NR > 1 { print }' "$0"; exit 0 ;;
        *) echo "Unknown argument: $1" >&2; usage >&2; exit 2 ;;
    esac
done
mkdir -p "$deps" "$sdk"
deps="$(cd "$deps" && pwd)"
sdk="$(cd "$sdk" && pwd)"
export ANDROID_SDK="$sdk"

say() { printf '\n== %s\n' "$*"; }
fail() { printf '\nerror: %s\n' "$*" >&2; exit 1; }
as_root() {
    if [ "$(id -u)" -eq 0 ]; then "$@"; else sudo "$@"; fi
}

if [ "$install_packages" = 1 ]; then
    if command -v apt-get >/dev/null 2>&1; then
        say "Installing host build packages (Debian/Ubuntu)"
        as_root apt-get update
        as_root apt-get install -y \
            git build-essential cmake ninja-build openjdk-17-jdk-headless \
            python3 python3-pil curl tar zip unzip file
    else
        cat >&2 <<'EOF'
No apt-get was found. Install these packages with your distribution's package manager:
  git, build-essential/gcc/g++, cmake, ninja, JDK 17, Python 3 with Pillow, curl, tar, zip, unzip, file
EOF
    fi
fi

say "Checking host build tools"
missing=()
for tool in git cmake ninja javac java curl tar zip unzip python3 sha1sum; do
    command -v "$tool" >/dev/null 2>&1 || missing+=("$tool")
done
python3 -c 'import PIL' >/dev/null 2>&1 || missing+=("python3-pil")
if [ "${#missing[@]}" != 0 ]; then
    echo "Missing host tools: ${missing[*]}" >&2
    cat >&2 <<'EOF'
On Debian/Ubuntu install them with:
  sudo apt-get install -y git build-essential cmake ninja-build openjdk-17-jdk-headless \
    python3 python3-pil curl tar zip unzip file
or rerun this script without --no-packages.
EOF
    exit 1
fi

CMDLINE_VERSION=11076708
# (SHA-1 from Google's Android repository manifest for commandlinetools-linux-11076708_latest.zip.)
CMDLINE_SHA1=d313adb7aedccf6cf0cfca51ec180f0059f5f8f8
CMDLINE_URL="https://dl.google.com/android/repository/commandlinetools-linux-${CMDLINE_VERSION}_latest.zip"
sdkmanager="$sdk/cmdline-tools/latest/bin/sdkmanager"
if [ ! -x "$sdkmanager" ]; then
    say "Downloading Android command-line tools"
    archive="$deps/commandlinetools-linux-${CMDLINE_VERSION}_latest.zip"
    if [ -s "$archive" ] && ! echo "$CMDLINE_SHA1  $archive" | sha1sum -c --quiet >/dev/null 2>&1; then
        rm -f "$archive"
    fi
    if [ ! -s "$archive" ]; then
        curl -fL --retry 3 -o "$archive.part" "$CMDLINE_URL"
        mv "$archive.part" "$archive"
    fi
    echo "$CMDLINE_SHA1  $archive" | sha1sum -c --quiet ||
        fail "Android command-line tools do not match the pinned checksum: $archive"
    rm -rf "$sdk/cmdline-tools/.tmp" "$sdk/cmdline-tools/latest"
    mkdir -p "$sdk/cmdline-tools/.tmp"
    unzip -q "$archive" -d "$sdk/cmdline-tools/.tmp"
    mv "$sdk/cmdline-tools/.tmp/cmdline-tools" "$sdk/cmdline-tools/latest"
    rmdir "$sdk/cmdline-tools/.tmp"
    sdkmanager="$sdk/cmdline-tools/latest/bin/sdkmanager"
fi
[ -x "$sdkmanager" ] || fail "sdkmanager was not installed in $sdk/cmdline-tools/latest/bin"

say "Installing Android SDK packages (platform 34, build-tools 34.0.0, NDK 27.2.12479018)"
set +o pipefail
yes | "$sdkmanager" --sdk_root="$sdk" --licenses >/dev/null || true
set -o pipefail
"$sdkmanager" --sdk_root="$sdk" \
    "platform-tools" "platforms;android-34" "build-tools;34.0.0" "ndk;27.2.12479018"

[ -f "$sdk/ndk/27.2.12479018/build/cmake/android.toolchain.cmake" ] || fail "NDK 27.2.12479018 is missing in $sdk"
[ -x "$sdk/build-tools/34.0.0/aapt2" ] || fail "build-tools 34.0.0 are missing in $sdk"
[ -f "$sdk/platforms/android-34/android.jar" ] || fail "platform 34 is missing in $sdk"

gba_work="${GBAW_WORK:-$root/build-gba-work}"
if [ "$prepare_gba" = 1 ]; then
    bash "$root/tools/gba/setup_deps.sh" --work "$gba_work"
    gba_work="$(cd "$gba_work" && pwd)"
fi

envfile="$deps/env.sh"
{
    echo "# Generated by tools/android/setup_deps.sh"
    printf '[ -n "${ANDROID_SDK:-}" ] || ANDROID_SDK=%q\n' "$sdk"
    echo 'export ANDROID_SDK'
    if [ "$prepare_gba" = 1 ]; then
        printf '[ "${GBAW_WORK+x}" ] || GBAW_WORK=%q\n' "$gba_work"
        echo 'export GBAW_WORK'
        printf '[ "${SSR_GBA_DIR+x}" ] || SSR_GBA_DIR=%q\n' "$root/gba"
        echo 'export SSR_GBA_DIR'
    fi
} > "$envfile"

say "Done"
echo "Environment written to $envfile"
echo "(tools/android/build_all.sh loads build-android-deps/env.sh automatically; for another folder set FULLDEX_ANDROID_ENV=$envfile)"
echo "Now run:"
echo "  tools/android/build_all.sh <your SoulSilver US.nds>"
echo "SDL2 source is fetched automatically into build-android-deps/ by the build."
