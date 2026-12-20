# FullDex 3DS translator

The `port/translator` sources and `port/switch/game_module.h` are copied unchanged from
[Olmectron/toronja-loader v0.2.1](https://github.com/Olmectron/toronja-loader/tree/v0.2.1),
part of the EUPL-1.2 3dsrecomp/Toronja Loader work. See `LICENSE` and
`THIRD_PARTY_LICENSES.md` in this folder.

FullDex's Switch 2 all-games build enables `SSR_3DS_TRANSLATOR=ON`. The adapter in
`frontend/three_ds_*.{h,cpp}` reads a plain, decrypted `.3ds` cartridge and runs this
translator in-process, writing a prepared `code.nxm` module and manifest under the
FullDex folder's `3ds-prepared/` directory. On-device preparation currently supports
Pokemon Y (`EK2A`); the original ROM remains required at playback time for its RomFS.

Playback is handed to the FullDex playback runtime NRO at
`sdmc:/switch/fulldex-3ds-player/fulldex-3ds-player.nro`, built for both Switch targets by
`tools/switch/build_player.sh` from pinned Toronja Loader v0.2.1 plus
`third_party/fulldex-3ds-player/fulldex-player.patch`. The interface hash in
`frontend/switch_platform.cpp` must match that runtime's `cpu.h` (both use Toronja Loader
v0.2.1).

Only the translation and preparation path is included here: no game files, keys, saves,
updates, DLC or mods are included. The initial cartridge reader does not verify cartridge
section hashes.
