"""Validate and package the ROM-free all-games Switch 1 release."""
import hashlib
import os
import re
import struct
import sys
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parents[2]
build = root / "build-switch-all"
out = Path(sys.argv[1]).resolve() if len(sys.argv) == 2 else Path(os.environ["FULLDEX_DIST"]).resolve() if os.environ.get("FULLDEX_DIST") else root / "dist-switch1"
version = re.search(r'^#define FULLDEX_VERSION "([^"]+)"',
                    (root / "frontend/version.h").read_text(), re.M)[1]
title = "Pokemon Fulldex"
name = f"{title} v{version}"
nro = (build / "ssrecomp.nro").read_bytes()
icon = (build / "icon.jpg").read_bytes()
player = (root / "build-3ds-player/out/switch/fulldex-3ds-player.nro").read_bytes()

def check(ok, message):
    if not ok:
        raise ValueError(message)

check(nro[16:20] == b"NRO0", "Invalid NRO")
check(len(player) > (1 << 20) and player[16:20] == b"NRO0", "Invalid FullDex 3DS player NRO")
assets = struct.unpack_from("<I", nro, 24)[0]
check(nro[assets:assets + 4] == b"ASET", "Missing asset header")
io, il, no, nl, ro, rl = struct.unpack_from("<6Q", nro, assets + 8)
check(icon.startswith(b"\xff\xd8") and nro[assets + io:assets + io + il] == icon,
      "NRO icon mismatch")
nacp = nro[assets + no:assets + no + nl]
check(nacp[:512].split(b"\0")[0].decode("utf-8") == title, "NRO title mismatch")
check(nacp[0x3060:0x3070].split(b"\0")[0].decode() == version, "NRO version mismatch")
check(rl > 0 and nro[assets + ro:assets + ro + rl], "Missing ROMFS")
out.mkdir(parents=True, exist_ok=True)
(out / (name + ".nro")).write_bytes(nro)
(out / "fulldex-3ds-player.nro").write_bytes(player)
folder = "switch/pokemon-ds-wide/"
player_folder = "switch/fulldex-3ds-player/"
archive = out / "pokemon-ds-wide-all-switch.zip"
with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as z:
    z.writestr(folder + name + ".nro", nro)
    z.writestr(player_folder + "fulldex-3ds-player.nro", player)
    z.mkdir(folder + "roms/")
    for source, target in [
        ("LICENSE", "LICENSE.txt"), ("LICENSE-Noto.txt", "LICENSE-Noto.txt"),
        ("NOTICE", "NOTICE.txt"),
        ("frontend/fonts/FONT-LICENSES.txt", "FONT-LICENSES.txt"),
        ("third_party/PKSM-Core/LICENSE", "LICENSE-PKSM.txt"),
        ("third_party/fulldex-3ds/LICENSE", "LICENSE-3dsrecomp-EUPL.txt"),
        ("third_party/fulldex-3ds/THIRD_PARTY_LICENSES.md", "THIRD_PARTY_LICENSES.txt"),
        ("tools/switch/forwarder/nx-hbloader.LICENSE.md", "LICENSE-nx-hbloader.txt"),
        ("docs/howto/HOW-TO-SWITCH.txt", "HOW-TO.txt"),
    ]:
        z.write(root / source, folder + target)
    if (root / "gba/art/README.md").exists():
        z.write(root / "gba/art/README.md", folder + "GBA-COVER-ART.txt")
    z.write(Path(os.environ.get("GBAW_WORK", root / "build-gba-work")) / "mgba/LICENSE",
            folder + "LICENSE-mGBA.txt")
with zipfile.ZipFile(archive) as z:
    check(z.testzip() is None, "Archive CRC failure")
with (out / "SHA256SUMS").open("w") as f:
    for path in (out / (name + ".nro"), out / "fulldex-3ds-player.nro", archive):
        print(hashlib.sha256(path.read_bytes()).hexdigest(), "  " + path.name, file=f)
print(f"Verified Switch 1 {name}: {archive}")
