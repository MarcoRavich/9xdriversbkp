#!/usr/bin/env python3
"""Audit the generated PE32 without non-standard Python packages."""
from pathlib import Path
import hashlib
import os
import re
import shutil
import struct
import subprocess

root = Path(__file__).resolve().parent
path = root / '9xdriversbkp.exe'
b = path.read_bytes()
u16 = lambda p: struct.unpack_from('<H', b, p)[0]
u32 = lambda p: struct.unpack_from('<I', b, p)[0]
assert b[:2] == b'MZ'
pe = u32(0x3c)
assert b[pe:pe+4] == b'PE\0\0'
machine = u16(pe+4)
sections = u16(pe+6)
opt_size = u16(pe+20)
opt = pe+24
assert machine == 0x14c
assert u16(opt) == 0x10b
assert (u16(opt+40), u16(opt+42)) == (4,0)
assert (u16(opt+48), u16(opt+50)) == (4,0)
assert u16(opt+68) == 2
assert u16(opt+70) == 0
assert u32(opt+72) == u32(opt+76) == 262144
entries = [(u32(opt+96+i*8), u32(opt+100+i*8)) for i in range(16)]
assert entries[5][0] != 0  # relocations retained
for i in [3,4,9,10,13,14]:
    assert entries[i] == (0,0), (i,entries[i])
section_table = opt+opt_size
ranges = []
for i in range(sections):
    p = section_table+i*40
    ranges.append((u32(p+12), max(u32(p+8),u32(p+16)),u32(p+20)))
def offset(rva):
    for va,size,raw in ranges:
        if va <= rva < va+size:
            return raw+rva-va
    raise ValueError(f'Unmapped RVA {rva:x}')
def cstr(p):
    return b[p:b.index(b'\0',p)].decode('ascii')
imports = {}
p = offset(entries[1][0])
while any(b[p:p+20]):
    lookup,stamp,chain,name,iat = struct.unpack_from('<IIIII',b,p)
    dll = cstr(offset(name))
    t = offset(lookup or iat)
    symbols = []
    while u32(t):
        rva = u32(t)
        assert not rva & 0x80000000, 'Unexpected ordinal import'
        symbols.append(cstr(offset(rva)+2)); t+=4
    imports[dll.lower()] = symbols
    p+=20
expected = {'kernel32.dll','user32.dll','gdi32.dll','advapi32.dll','shell32.dll','ole32.dll'}
assert set(imports) == expected
assert not any('@' in s for syms in imports.values() for s in syms)
assert not any(s.endswith('W') for syms in imports.values() for s in syms)
# Decode the resource tree independently of the object writer, then compare
# the executable's group metadata and bitmap against the original ICO bytes.
def resource_data(kind, name):
    base = offset(entries[2][0])
    directory = base
    for level, key in enumerate((kind, name, 0)):
        count = u16(directory + 12) + u16(directory + 14)
        ids = {u32(directory + 16 + 8*i): u32(directory + 20 + 8*i)
               for i in range(count)}
        value = ids[key]
        assert bool(value & 0x80000000) == (level < 2)
        directory = base + (value & 0x7fffffff)
    start, size = offset(u32(directory)), u32(directory + 4)
    return b[start:start+size]

icon = (root / 'assets' / '9xdriversbkp.ico').read_bytes()
group = resource_data(14, 101)
assert group[:18] == icon[:18]
size, start = struct.unpack_from('<II', icon, 14)
assert resource_data(3, struct.unpack_from('<H', group, 18)[0]) == icon[start:start+size]
assert u32(pe+8) == 0
objdump = os.environ.get('LLVM_OBJDUMP') or shutil.which('llvm-objdump') or shutil.which('objdump')
if not objdump:
    raise SystemExit('Install llvm-objdump or GNU objdump for the instruction audit.')
dis = subprocess.check_output([objdump,'-d',str(path)],text=True)
assert not re.search(r'\b(?:cmov\w*|xmm\d+|ymm\d+|zmm\d+|mm[0-7]|bswap\w*|cpuid|rdtsc|pause)\b',dis,re.I)
sha = hashlib.sha256(b).hexdigest()
lines = [
    '9xdriversbkp 1.2.0-rc2 - static executable audit',
    f'Size in bytes: {len(b)}', f'SHA-256: {sha}',
    'Format: PE32 Intel i386 Windows GUI. OS and subsystem versions: 4.0.',
    'DLL characteristics: 0. Stack reserve and commit: 262144 bytes.',
    'Relocations present. No TLS, CLR, load configuration or delay imports.',
    'No C runtime imports, Unicode W imports or decorated import names.',
    'No CMOV, MMX/SSE registers, BSWAP, CPUID, RDTSC or PAUSE found in disassembly.',
    'PE timestamp: zero.',
    'Icon: RT_GROUP_ICON 101, RT_ICON 1, bitmap and group match the supplied ICO.',
    '', 'Imported DLLs and symbols:',
]
for dll in sorted(imports):
    lines += [dll, *['  '+s for s in imports[dll]], '']
lines.append('This static audit does not exercise the Windows 9x loader, GUI or devices.')
(root / 'AUDIT.TXT').write_bytes(('\r\n'.join(lines)+'\r\n').encode('ascii'))
print('\n'.join(lines[:10]))
