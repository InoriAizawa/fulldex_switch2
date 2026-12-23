# Android build

## Quick start (Linux or WSL2)

From the repository root:

```bash
bash tools/android/setup_deps.sh
tools/android/build_all.sh
```

The release build generates address-only tables from checked-in layouts; no
ROM is needed to build it.

`setup_deps.sh` installs the host packages on Debian/Ubuntu, downloads Android command-line
tools (version `11076708`, SHA-1 verified), installs `platform-tools`,
`platforms;android-34`, `build-tools;34.0.0` and `ndk;27.2.12479018` into
`$ANDROID_SDK` (default `~/android-sdk`), fetches the shared GBA dependency into
`build-gba-work/`, and writes `build-android-deps/env.sh` with `ANDROID_SDK`, `GBAW_WORK`
and `SSR_GBA_DIR`. The Android build scripts load it automatically; caller environment
variables take precedence. SDL2's source is fetched by the build into
`build-android-deps/` with its pinned checksum. No third-party program is stored in the
repository.

## Options

```bash
bash tools/android/setup_deps.sh --sdk-dir /opt/android-sdk
bash tools/android/setup_deps.sh --deps-dir /path/to/deps
bash tools/android/setup_deps.sh --no-packages   # host packages already installed
bash tools/android/setup_deps.sh --no-gba        # DS-only setup; skip the GBA dependency
```

For a custom deps folder, set `FULLDEX_ANDROID_ENV=/path/to/deps/env.sh` (or
`FULLDEX_ANDROID_DEPS=/path/to/deps`) when building. `ANDROID_SDK=/other/sdk` on the build
command overrides the saved SDK path.

## Requirements

- Linux or WSL2 with Git, CMake, Ninja, Python 3 with Pillow, curl, tar, zip, unzip and a
  JDK 17 (`javac`, `java`)
- Android SDK: `platforms;android-34`, `build-tools;34.0.0`, `ndk;27.2.12479018`
- Shared GBA dependency (prepared by `setup_deps.sh`; skip with `--no-gba` or set
  `SSR_GBA_DIR=` empty for DS-only)

Output: `build-android-dist/pokemon-ds-wide-android.apk`. Optional build variables:
`SSR_ANDROID_ABIS="arm64-v8a"` for a phone-only APK (default `arm64-v8a x86_64`),
`SSR_ANDROID_KEY`, `SSR_ANDROID_ICON`, `SSR_PC_ART`, `SSR_GBA_DIR`, `GBAW_WORK`. Full
developer notes are in
[`docs/DEVELOPING.md`](../../docs/DEVELOPING.md#android-build).
