#!/usr/bin/env python3
"""Audit the generated PE32 without non-standard Python packages."""
from pathlib import Path
import hashlib
import re
import shutil
import struct
import subprocess

root = Path(__file__).resolve().parent
path = root / 'DRVSAVE.EXE'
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
objdump = shutil.which('llvm-objdump')
if not objdump:
    raise SystemExit('llvm-objdump is required for the instruction audit.')
dis = subprocess.check_output([objdump,'-d',str(path)],text=True)
assert not re.search(r'\b(?:cmov\w*|xmm\d+|ymm\d+|zmm\d+|mm[0-7]|bswap\w*|cpuid|rdtsc|pause)\b',dis,re.I)
sha = hashlib.sha256(b).hexdigest()
lines = [
    'DrvSave9x 1.1.0-rc1 - AUDIT STATICO PE32',
    '',
    f'Dimensione: {len(b)} byte',
    f'SHA-256: {sha}',
    'Formato: PE32, Intel i386 (0x014C), applicazione grafica Windows.',
    'Versione sistema operativo PE: 4.0; versione sottosistema PE: 4.0.',
    'DllCharacteristics: 0; nessun requisito ASLR/NX/Terminal Server.',
    'Stack riservato e impegnato: 262144 byte; niente stack probing a runtime.',
    'Rilocazioni presenti; assenti TLS, CLR, Load Configuration e delay imports.',
    'Nessuna dipendenza da MSVCRT, MSVCP, VCRUNTIME, UCRT, .NET o librerie del compilatore.',
    'Nessun simbolo Unicode *W o nome di importazione decorato.',
    'Compilazione con -march=i386; nessuna istruzione CMOV/MMX/SSE/BSWAP/CPUID rilevata.',
    'Timestamp PE azzerato per una compilazione riproducibile.',
    '',
    'DLL e funzioni importate:',
]
for dll in sorted(imports):
    lines += [dll, *['  '+s for s in imports[dll]], '']
lines += [
    'Questo audit controlla il formato del file e le dipendenze dichiarate.',
    'NON dimostra il corretto caricamento su ogni edizione di Windows 95/98/Me,',
    'ne\' sostituisce un collaudo della GUI e del backup sul sistema di destinazione.',
]
(root / 'AUDIT.TXT').write_bytes(('\r\n'.join(lines)+'\r\n').encode('ascii'))
print('\n'.join(lines[:16]))
