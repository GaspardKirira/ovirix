#!/usr/bin/env python3
"""Export exactly the engine's authored procedural pixels as original PNG references."""
from pathlib import Path
import json
import struct
import subprocess
import zlib
root = Path(__file__).resolve().parents[1]
guard = subprocess.run(['python3', str(root / 'scripts/check_resources.py')],
                       capture_output=True, text=True, check=True)
resources = json.loads(guard.stdout)
print(guard.stdout, end='')
subprocess.run(['nice', '-n', '10', 'ionice', '-c', '2', '-n', '7',
                'cmake', '--build', str(root / 'build/host'), '--parallel',
                str(resources['workers']), '--target', 'export_terrain_textures'], check=True)
raw = root / 'build/texture-reference-rgba'
subprocess.run([str(root / 'build/host/export_terrain_textures'), str(raw)], check=True)
output = root / 'art/textures/natural'
output.mkdir(parents=True, exist_ok=True)
def chunk(kind, data):
    return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
for path in sorted(raw.glob('*.rgba')):
    pixels = path.read_bytes()
    assert len(pixels) == 32 * 32 * 4
    scanlines = b''.join(b'\0' + pixels[y * 128:(y + 1) * 128] for y in range(32))
    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 32, 32, 8, 6, 0, 0, 0))
    png += chunk(b'IDAT', zlib.compress(scanlines, 9)) + chunk(b'IEND', b'')
    (output / (path.stem + '.png')).write_bytes(png)
print('PNG reference files:', len(list(output.glob('*.png'))))
