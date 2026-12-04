"""Write a PE/COFF resource object from the supplied single-image Windows ICO.

Directory and data offsets are relative to the resource section. Each payload
RVA uses an IMAGE_REL_I386_DIR32NB relocation resolved by the final linker.
"""
from pathlib import Path
import struct


def write_icon_object(icon: Path, obj: Path):
    ico = icon.read_bytes()
    if ico[:6] != struct.pack('<3H', 0, 1, 1):
        raise ValueError('Expected a single-image ICO')
    size, offset = struct.unpack_from('<II', ico, 14)
    bitmap = ico[offset:offset + size]
    if offset < 22 or len(bitmap) != size or bitmap[:4] != struct.pack('<I', 40):
        raise ValueError('Expected a complete Windows DIB icon')
    group = ico[:6] + ico[6:18] + struct.pack('<H', 1)

    data = bytearray()

    def directory(entries):
        data.extend(struct.pack('<IIHHHH', 0, 0, 0, 0, 0, len(entries)))
        for key, target, subdirectory in entries:
            data.extend(struct.pack('<II', key, target | (0x80000000 if subdirectory else 0)))

    # Three-level tree: type, resource ID, language (neutral).
    directory([(3, 32, True), (14, 80, True)])
    directory([(1, 56, True)])
    directory([(0, 128, False)])
    directory([(101, 104, True)])
    directory([(0, 144, False)])
    for position, payload in [(160, bitmap), (160 + size, group)]:
        data.extend(struct.pack('<IIII', position, len(payload), 0, 0))
    data.extend(bitmap + group)
    reloc = b''.join(struct.pack('<IIH', addr, 0, 7) for addr in [128, 144])
    header = struct.pack('<HHIIIHH', 0x14c, 1, 0, 60 + len(data) + len(reloc), 1, 0, 0)
    section = struct.pack('<8sIIIIIIHHI', b'.rsrc', 0, 0, len(data), 60,
                          60 + len(data), 0, 2, 0, 0x40300040)
    symbol = struct.pack('<8sIhHBB', b'.rsrc', 0, 1, 0, 3, 0)
    obj.write_bytes(header + section + data + reloc + symbol + struct.pack('<I', 4))
