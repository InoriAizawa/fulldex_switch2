"""Validate and package a ROM-free full Switch 2 build on Linux."""
import ctypes
import hashlib
import os
import re
import shutil
import struct
import subprocess
import sys
import zipfile
from pathlib import Path

root = Path(__file__).resolve().parents[2]
build = root / 'build-switch2-all'
out = Path(sys.argv[1]).resolve() if len(sys.argv) == 2 else Path(os.environ['FULLDEX_DIST']).resolve() if os.environ.get('FULLDEX_DIST') else root / 'dist-switch2'
title = 'Pokemon Fulldex'
version = re.search(r'^#define FULLDEX_VERSION "([^"]+)"', (root / 'frontend/version.h').read_text(), re.M)[1]
name = f'{title} v{version}'


def check(ok, message):
    if not ok:
        raise ValueError(message)


subprocess.run([sys.executable, root / 'tools/regions/audit_coverage.py',
                '--funcs', build / 'romfs/funcs', '--portable', root / 'build-gen-tables/rc_portable.cpp'], check=True)
nro = (build / 'ssrecomp.nro').read_bytes()
nso = (build / (name + '.nso')).read_bytes()
icon = (build / 'icon.jpg').read_bytes()
player = (root / 'build-3ds-player/out/switch2/fulldex-3ds-player.nro').read_bytes()
check(nro[16:20] == b'NRO0' and nso[:4] == b'NSO0', 'Invalid executable')
check(len(player) > (1 << 20) and player[16:20] == b'NRO0', 'Invalid FullDex 3DS player NRO')
assets = struct.unpack_from('<I', nro, 24)[0]
check(nro[assets:assets+4] == b'ASET', 'Missing asset header')
io, il, no, nl, ro, rl = struct.unpack_from('<6Q', nro, assets+8)
check(icon.startswith(b'\xff\xd8') and nro[assets+io:assets+io+il] == icon, 'Icon mismatch')
nacp = nro[assets+no:assets+no+nl]
check(nacp[:512].split(b'\0')[0].decode() == title, 'Title mismatch')
check(nacp[0x3060:0x3070].split(b'\0')[0].decode() == version, 'Version mismatch')
romfs = nro[assets+ro:assets+ro+rl]
tables = list((build / 'romfs/funcs').glob('*.txt'))
for path in tables:
    check(path.name.encode() in romfs and path.read_bytes() in romfs, f'Missing {path.name}')
shaders = list((build / 'deko_shaders').glob('*.dksh'))
check(len(shaders) == 9 and all(s.read_bytes().startswith(b'DKSH') for s in shaders), 'Incomplete shader set')
offset, _, size = struct.unpack_from('<III', nso, 0x20)
if nso[12] & 2:
    compressed = struct.unpack_from('<I', nso, 0x64)[0]
    buf = ctypes.create_string_buffer(size)
    decode = ctypes.CDLL('liblz4.so.1').LZ4_decompress_safe
    check(decode(nso[offset:offset+compressed], buf, compressed, size) == size, 'NSO decompression')
    data = buf.raw
else:
    data = nso[offset:offset+size]
brand = title.encode() + b'\0' + version.encode() + b'\0' + icon
for binary in (data, nro[:assets]):
    check(brand in binary, 'Missing compiled branding')
    for marker in (b'[gba] SDL sound', b'[widegpu-diag]', b'[jit] Switch 2 jitCreate', b'Pokemon SoulSilver (USA)'):
        check(marker in binary, f'Missing {marker!r}')
    check(b'[gba-diag] allowing non-Pokemon GBA' not in binary, 'Non-Pokémon GBA diagnostic bypass still enabled')
    for marker in (b'[gba-paired]', b'[gba-compare]', b'[gba-callback]', b'[gba-nav-test]', b'gba-audio-diag-'):
        check(marker not in binary, f'Unexpected GBA diagnostic: {marker!r}')
    for game in ('emerald', 'firered', 'leafgreen', 'ruby', 'sapphire'):
        path = root / 'gba/art' / f'{game}.jpg'
        if path.exists():
            image = path.read_bytes()
            check(image not in binary, f'Unexpected embedded GBA cover: {game}')
out.mkdir(exist_ok=True)
shutil.copyfile(build / (name + '.nso'), out / (name + '.nso'))
shutil.copyfile(build / 'ssrecomp.nro', out / (name + '.nro'))
(out / 'fulldex-3ds-player.nro').write_bytes(player)
drako_license = None
if os.environ.get('SSR_DRAKO3D_LICENSE'):
    candidate = Path(os.environ['SSR_DRAKO3D_LICENSE']).expanduser()
    if candidate.is_file():
        drako_license = candidate
if drako_license is None and os.environ.get('SSR_DRAKO_INCLUDE'):
    candidate = Path(os.environ['SSR_DRAKO_INCLUDE']).expanduser().resolve().parent / 'LICENSE'
    if candidate.is_file():
        drako_license = candidate
if drako_license is None and (root.parent / 'drako3d' / 'LICENSE').is_file():
    drako_license = root.parent / 'drako3d' / 'LICENSE'
check(drako_license is not None,
      'drako3d LICENSE not found; set SSR_DRAKO3D_LICENSE or clone drako3d beside FullDex')
folder = 'switch/pokemon-ds-wide/'
player_folder = 'switch/fulldex-3ds-player/'
archive = out / 'pokemon-ds-wide-all-switch2.zip'
with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED) as z:
    z.writestr(folder + name + '.nro', nro)
    z.writestr(player_folder + 'fulldex-3ds-player.nro', player)
    z.mkdir(folder + 'roms/')
    for source, target in [('LICENSE', 'LICENSE.txt'), ('LICENSE-Noto.txt', 'LICENSE-Noto.txt'),
                           ('NOTICE', 'NOTICE.txt'),
                           ('frontend/fonts/FONT-LICENSES.txt', 'FONT-LICENSES.txt'),
                           ('third_party/PKSM-Core/LICENSE', 'LICENSE-PKSM.txt'),
                           ('third_party/fulldex-3ds/LICENSE', 'LICENSE-3dsrecomp-EUPL.txt'),
                           ('third_party/fulldex-3ds/THIRD_PARTY_LICENSES.md', 'THIRD_PARTY_LICENSES.txt'),
                           ('tools/switch/forwarder/nx-hbloader.LICENSE.md', 'LICENSE-nx-hbloader.txt'),
                           ('docs/howto/HOW-TO-SWITCH2.txt', 'HOW-TO.txt')]:
        z.write(root / source, folder + target)
    z.write(drako_license, folder + 'LICENSE-drako3d.txt')
    z.write(Path(os.environ.get('GBAW_WORK', root / 'build-gba-work')) / 'mgba/LICENSE',
            folder + 'LICENSE-mGBA.txt')
    if (root / 'gba/art/README.md').exists():
        z.write(root / 'gba/art/README.md', folder + 'GBA-COVER-ART.txt')
    z.write(root / 'docs/SWITCH2-GBA-AUDIO-REPEL.md', folder + 'GBA-AUDIO-REPEL.md')
with zipfile.ZipFile(archive) as z:
    check(z.testzip() is None, 'Archive CRC failure')
with (out / 'SHA256SUMS').open('w') as f:
    for path in (out / (name + '.nro'), out / (name + '.nso'), out / 'fulldex-3ds-player.nro', archive):
        print(hashlib.sha256(path.read_bytes()).hexdigest(), '  ' + path.name, file=f)
print(f'Verified {name}: {len(tables)} tables, {len(shaders)} shaders. {archive}')
