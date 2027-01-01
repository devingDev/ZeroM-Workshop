"""Reject development markers in every loadable segment of a tester plugin."""
import struct
import sys
import zlib
from pathlib import Path

def check(data, name):
    if data[:4] != b'SCE\0':
        raise ValueError(name + ' is not a Vita plugin')
    elf, headers, _, segments = struct.unpack_from('<4Q', data, 64)
    count, = struct.unpack_from('<H', data, elf + 44)
    loads = []
    for i in range(count):
        kind, = struct.unpack_from('<I', data, headers + i * 32)
        if kind != 1:
            continue
        off, size, compression, encryption = struct.unpack_from('<4Q', data, segments + i * 32)
        if encryption != 2 or off + size > len(data) or compression not in (1, 2):
            raise ValueError(name + ' has an unreadable segment')
        part = data[off:off+size]
        loads.append(zlib.decompress(part) if compression == 2 else part)
    if not loads:
        raise ValueError(name + ' has no loadable segments')
    for marker in (b'zeromdev', b'zerom_cmd', b'kload ', b'pluginreload.suprx',
                   b'build pipe test next to me', b'build reaction test', b'build full storage test',
                   b'use a nether portal', b'find ancient debris nearby', b'travelling through a nether portal'):
        if any(marker in part.lower() for part in loads):
            raise ValueError(f'{name} contains development marker {marker!r}')

if __name__ == '__main__':
    check(Path(sys.argv[1]).read_bytes(), sys.argv[1])
