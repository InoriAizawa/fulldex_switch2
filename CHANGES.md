# FullDex changes and release status

This document summarizes the work in the archived `feature/switch2-support`
workspace, including the current uncommitted release-preparation changes. It
is a review guide, not a record of every upstream change in FullDex 1.9.3.
The branch work began at `d13ee94`; the upstream `v1.9.3` tag
(`6eaf6414e908363d461a66df92dd3c056376d07b`) was also consulted when
restoring the Switch 1 workflow. The project-wide release history remains in
[`CHANGELOG.md`](CHANGELOG.md).

## Switch 2

- Added a separate Switch 2 build and release archive,
  `pokemon-ds-wide-all-switch2.zip`. The Switch 2 port uses libounce, kaiHEN,
  drako3d and uam2, with build outputs kept separate from Switch 1.
- Added Switch 2 JIT and graphics integration, including OpenGL context and
  thread handling, wide-GPU adjustments, and platform-specific JIT fixes.
- Added a Switch 2 GBA audio path using SDL queued output and an Emerald
  Repel polling helper. See
  [`docs/SWITCH2-GBA-AUDIO-REPEL.md`](docs/SWITCH2-GBA-AUDIO-REPEL.md).
- The Switch 1 HOME Menu forwarder is not included in the Switch 2 build;
  HOME Menu icon installation is not currently available on Switch 2.

## Pokémon 3DS preparation and playback

- Added in-process preparation for Switch 2 using the Toronja
  Loader/3dsrecomp translator. The launcher now selects the matching title
  and reads the completed manifest's title ID instead of treating every
  prepared game as Pokémon Y. The supported list is Pokémon X, Y, Omega Ruby,
  Alpha Sapphire, Ultra Sun and Ultra Moon.
- Added a file browser for selecting the player's matching decrypted `.3ds`
  and a progress dialog. Preparation writes into a new folder under
  `<FullDex folder>/3ds-prepared/`; it does not replace an existing
  preparation folder. The original `.3ds` remains necessary for RomFS.
- After preparation, the new game is added to the active list without
  requiring a FullDex restart. Existing prepared Pokémon Y manifests remain
  discoverable.
- Added the separate FullDex 3DS playback player, built from pinned Toronja
  Loader v0.2.1 and `third_party/fulldex-3ds-player/fulldex-player.patch`.
  The patch provides the FullDex pause menu, paused-game backdrop, VBlank
  pause, input suppression on resume and direct boot of prepared games.
  `switch-ffmpeg` or an equivalent Switch FFmpeg build with AAC support is
  required. The Switch 2 archive includes the player at
  `/switch/fulldex-3ds-player/fulldex-3ds-player.nro`.
- **Switch 2 only:** the on-device translator is not enabled in the Switch 1
  build. The separate player is no longer built or packaged for Switch 1;
  its existing PC-prepared 3DS workflow remains in place.
- The earlier PC Pokémon-specific rearranged battle/menu interface and true
  3DS widescreen have **not** been added to this Switch 2 player. The
  experimental overlay and diagnostic work in `/home/opencode/fulldex-next`
  is separate from this archived release workspace.

## Artwork and launcher

- Added optional SteamGridDB search and cover selection with a user-supplied
  API key, key verification and removal, local caching, and redirect
  protection for credential-bearing requests.
- Added local PNG/JPEG browsing, a fit-or-crop choice for non-square images,
  smaller artwork dialogs and 3DS cartridge icon fallback on supported
  platforms. Source image files are preserved.
- Removed built-in fallback GBA cover artwork from the executable; users may
  supply their own artwork.

## Build, packaging and documentation

- Added Switch 2 dependency setup and all-games build scripts under
  [`tools/switch2/`](tools/switch2/), and a release packager that checks the
  NRO/NSO, branding, regional tables, shaders, licences and archive.
- Added dependency setup helpers for PC, Android, Mac, iOS and shared GBA
  development. Downloaded tools and build dependencies go into ignored build
  folders rather than being committed as binaries.
- Updated the all-games release builds across PC, Android, Mac, iOS and both
  Switch models to generate address-only tables from checked-in layouts
  without needing a ROM.
- Restored the original Switch 1 build entry point and release layout; the
  Switch 1-specific setup wrapper and separate player packager added during
  this work were removed. Switch 1 and Switch 2 builds remain separate.
- Updated [`README.md`](README.md), [`docs/DEVELOPING.md`](docs/DEVELOPING.md),
  platform build notes, the Switch installation guides and the changelog.
  Credits and licence information were updated for the new dependencies,
  including FFmpeg's AAC decoder.
- No ROMs, generated game code, saves, credentials or Nintendo artwork are
  intended to be included in the repository or release archives.

## Verification and remaining release work

- The user reported successful on-device recompilation testing across the
  supported 3DS games. The **latest generalized launcher changes**—selection,
  identification and immediate listing of prepared titles—still need their
  own Switch 2 hardware validation.
- A clean, isolated Switch 2 build completed, and its packaging checks passed.
  The archive was checked for integrity and inspected for ROM, save and
  generated module file extensions. The validation archive is under the
  ignored `build-prod-validation-20261223/` directory; it is not a published
  production release.
- A separate Switch 1 configuration compiled with the on-device translator
  disabled. This was a ROM-free compile check, **not** a complete Switch 1
  release-package or hardware test.
- ROM-free tests passed for the six prepared-title IDs, malformed manifests,
  the Switch 2-only translator guard and the Switch 1 player-packaging guard.
- The archived workspace still has uncommitted changes. Nothing from this
  release-preparation work has been pushed.

Review the diff, validate the current Switch 2 launcher on hardware, and
perform the final release/package review before committing or publishing.
