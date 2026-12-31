"""Offline checks for the course KunPeng Pro S11 build. Never opens a device."""
from hashlib import sha256
from pathlib import Path
from struct import unpack_from
import sys


def require(ok, name):
    if not ok:
        raise ValueError(name)


def verify(elf, raw, image):
    require(elf[:6] == b'\x7fELF\x02\x01' and unpack_from('<H', elf, 18)[0] == 183,
            'expected little-endian AArch64 ELF64')
    require(unpack_from('<Q', elf, 24)[0] == 0x29000000, 'wrong board entry')
    require(raw[56:60] == b'ARMd', 'missing ARM64 Image magic')
    require(image[:4] == b'\xaa\x55\xaa\x55' and image[8192:8199] == b'uimage\0',
            'unexpected board header')
    require(unpack_from('<I', image, 0x588)[0] == len(image), 'total size')
    require(unpack_from('<II', image, 0x474) == (8192, len(image)-8192), 'payload size')
    require(unpack_from('<II', image, 0x2058) == (256, len(image)-8448), 'body size')
    for offset, data in [(0x560, image[:0x560]), (0x40, image[8192:]), (0x2018, image[8448:])]:
        require(image[offset:offset+32] == sha256(data).digest(), f'digest at {offset:#x}')
    require(image[8448:] == raw + bytes(-len(raw) % 512), 'body differs from binary')
    for marker in (b'mode=CVAL', b'tstat', b'hwinfo', b'bench', b'wdg bite', b'reboot'):
        require(marker in raw, f'missing {marker!r}')


if __name__ == '__main__':
    root = Path(sys.argv[1])
    data = (root/'miniEuler_310b.img').read_bytes()
    verify((root/'miniEuler.elf').read_bytes(), (root/'miniEuler.bin').read_bytes(), data)
    print(f'PASS offline checks: {len(data)} bytes, SHA256={sha256(data).hexdigest()}')
