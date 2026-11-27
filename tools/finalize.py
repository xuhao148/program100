#!/usr/bin/env python3
"""Install project icons and the G3A container's required checksum fields."""
from pathlib import Path
import struct
root = Path(__file__).resolve().parents[1]
data = bytearray((root / 'build/Program100.g3a').read_bytes())
for offset, name in ((0x1000, 'program-normal'), (0x4000, 'program-selected')):
    icon = (root / 'assets' / (name + '.rgb565')).read_bytes()
    if len(icon) != 92 * 64 * 2:
        raise SystemExit('Invalid project icon dimensions')
    data[offset:offset + len(icon)] = icon
data[0x20:0x24] = bytes(4)
data[-4:] = bytes(4)
checksum = sum(data) & 0xffffffff
struct.pack_into('>I', data, 0x20, checksum)
struct.pack_into('>I', data, len(data) - 4, checksum)
(root / 'build/Program100.g3a').write_bytes(data)
print('Finalized Program100.g3a:', len(data), 'bytes')
