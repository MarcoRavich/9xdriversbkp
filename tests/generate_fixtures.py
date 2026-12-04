#!/usr/bin/env python3
"""Deterministic, synthetic test inputs; no third-party binaries or drivers.
The Python standard-library zlib compressor is an independent DEFLATE oracle.
"""
from pathlib import Path
import hashlib
import random
import struct
import zlib

root = Path(__file__).resolve().parents[1] / 'build' / 'fixtures'
root.mkdir(parents=True, exist_ok=True)
u16 = lambda x: struct.pack('<H', x)
u32 = lambda x: struct.pack('<I', x)

def checksum(data):
    n = len(data) // 4 * 4
    x = 0
    for p in range(0, n, 4):
        x ^= struct.unpack_from('<I', data, p)[0]
    r = data[n:]
    # MS-CAB's remaining 1..3 bytes use the reverse order of full DWORDs.
    for i, b in enumerate(r):
        x ^= b << (8 * (len(r) - 1 - i))
    return x

def cabinet(files, method=1, strategy=zlib.Z_DEFAULT_STRATEGY, flags=0, reserve=False):
    data = b''.join(v for _, v in files)
    blocks = []
    for p in range(0, len(data), 32768):
        chunk = data[p:p + 32768]
        if method == 0:
            packed = chunk
        else:
            kw = dict(level=6, wbits=-15, strategy=strategy)
            if p:
                kw['zdict'] = data[max(0,p-32768):p]
            c = zlib.compressobj(**kw)
            packed = b'CK' + c.compress(chunk) + c.flush()
        head = u16(len(packed)) + u16(len(chunk)) + (b'XYZ' if reserve else b'')
        # Header/reserve and compressed payload have independent DWORD alignment.
        blocks.append(u32(checksum(head) ^ checksum(packed)) + head + packed)
    table = b''
    offset = 0
    for name, value in files:
        table += struct.pack('<IIHHHH', len(value), offset, 0, 0, 0, 0x20) + name.encode('ascii') + b'\0'
        offset += len(value)
    extra = b''
    if reserve:
        flags |= 4
        extra += struct.pack('<HBB', 2, 1, 3) + b'AB'
    if flags & 1:
        extra += b'previous.cab\0DISK1\0'
    if flags & 2:
        extra += b'next.cab\0DISK2\0'
    file_offset = 36 + len(extra) + 8 + int(reserve)
    data_offset = file_offset + len(table)
    size = data_offset + sum(map(len, blocks))
    header = b'MSCF' + u32(0) + u32(size) + u32(0) + u32(file_offset) + u32(0)
    header += bytes([3,1]) + u16(1) + u16(len(files)) + u16(flags) + u16(123) + u16(0)
    folder = u32(data_offset) + u16(len(blocks)) + u16(method) + (b'F' if reserve else b'')
    return header + extra + folder + table + b''.join(blocks)

rng = random.Random(90125)
random_block = rng.randbytes(32768)
payload = b'STANDALONE-9X-TEST\r\n' * 1051 + random_block + random_block + b'END'
(root/'payload.bin').write_bytes(payload)
files = [('prefix.txt', b'OFFSET-PREFIX' * 19), ('media\\bin\\payload.vxd', payload), ('empty.sys', b'')]
for name, method, strategy, reserve in [('stored',0,0,False),('mszip',1,zlib.Z_DEFAULT_STRATEGY,False),('fixed',1,zlib.Z_FIXED,False),('reserved',1,zlib.Z_DEFAULT_STRATEGY,True)]:
    (root/(name+'.cab')).write_bytes(cabinet(files,method,strategy,reserve=reserve))
raw = bytearray(cabinet(files))
raw[-1] ^= 0x40
(root/'checksum-bad.cab').write_bytes(raw)
(root/'truncated.cab').write_bytes(raw[:-17])
(root/'lzx.cab').write_bytes(cabinet(files,3))
(root/'multi.cab').write_bytes(cabinet(files,flags=3))
(root/'duplicate.cab').write_bytes(cabinet([('payload.vxd',b'A'),('PAYLOAD.VXD',b'B')]))
(root/'unsafe.cab').write_bytes(cabinet([('..\\escape.vxd',b'EVIL')]))
(root/'recover.cab').write_bytes(cabinet([('media\\payload.vxd', b'RECOVERED PAYLOAD')]))
(root/'recover-other.cab').write_bytes(cabinet([('media\\payload.vxd', b'DIFFERENT PAYLOAD')]))

# DEFLATE stream corpus: includes stored, fixed, dynamic, empty, long and cross-block history.
corpus = bytearray()
for i in range(150):
    strategy = [zlib.Z_DEFAULT_STRATEGY, zlib.Z_FIXED, zlib.Z_HUFFMAN_ONLY][i % 3]
    level = 0 if i % 11 == 0 else 6
    n = [0,1,2,63,64,255,256,1024,32768][i % 9]
    dictionary = rng.randbytes(32768) if i % 4 == 0 else b''
    raw = (dictionary[-n:] if dictionary and n and i % 5 == 0 else
           (b'abcde0123'*((n+8)//9))[:n] if i % 2 == 0 else rng.randbytes(n))
    kw = dict(level=level, wbits=-15, strategy=strategy)
    if dictionary:
        kw['zdict'] = dictionary
    c = zlib.compressobj(**kw)
    packed = c.compress(raw) + c.flush()
    corpus += struct.pack('<III',len(dictionary),len(raw),len(packed)) + dictionary + raw + packed
(root/'deflate-corpus.bin').write_bytes(corpus)

# CREG fixture: real layout, fabricated keys and values, no personal data.
class Node:
    def __init__(self, name, parent=None):
        self.name,self.parent,self.children,self.values = name,parent,[],[]
        self.i = 0
    def get(self, path):
        n = self
        for name in path.split('\\'):
            ch = next((x for x in n.children if x.name == name),None)
            if ch is None:
                ch = Node(name,n); n.children.append(ch)
            n = ch
        return n

head = Node('HKEY_LOCAL_MACHINE')
def value(path, key, val, typ=1):
    head.get(path).values.append((key, val.encode('ascii')+b'\0' if isinstance(val,str) else val,typ))
value('Software\\Microsoft\\Windows\\CurrentVersion','VersionNumber','4.10.2222')
value('Software\\Microsoft\\Windows\\CurrentVersion','SystemRoot','C:\\WINDOWS')
classkey='System\\CurrentControlSet\\Services\\Class\\MEDIA\\0000'
for k,v in [('InfPath','C:\\WINDOWS\\INF\\offline.inf'),('InfSection','Install'),('DriverDesc','Synthetic offline driver'),('ProviderName','Synthetic vendor'),('DriverVersion','1.2.3')]:
    value(classkey,k,v)
value('Enum\\PCI\\SYNTHETIC\\0000','Driver','MEDIA\\0000')
value('Enum\\PCI\\SYNTHETIC\\0000','DeviceDesc','Offline synthetic PCI device')
value('Enum\\PCI\\SYNTHETIC\\0000','HardwareID',b'PCI\\SYNTHETIC\0PCI\\ALT\0\0',7)
nodes=[]
def visit(n):
    n.i=len(nodes); nodes.append(n)
    for ch in n.children: visit(ch)
visit(head)
def noff(n): return 32 + n.i * 28 if n else 0xffffffff
nav=bytearray(b'RGKN'+u32(32+28*len(nodes))+u32(32)+u32(28*(len(nodes)-1))+b'\0'*16)
entries=b''
for n in nodes:
    siblings=n.parent.children if n.parent else [n]
    idx=siblings.index(n)
    nxt=siblings[idx+1] if idx+1<len(siblings) else None
    nav += u32(0)+u32(sum(n.name.upper().encode()))+u32(0xffffffff)+u32(noff(n.parent))+u32(noff(n.children[0] if n.children else None))+u32(noff(nxt))+u16(n.i)+u16(0)
    name=n.name.encode('ascii')
    vals=b''.join(u32(typ)+u32(0)+u16(len(k))+u16(len(v))+k.encode('ascii')+v for k,v,typ in n.values)
    length=20+len(name)+len(vals)
    entries+=u32(length)+u16(n.i)+u16(0)+u32(length)+u16(len(name))+u16(len(n.values))+u32(0)+name+vals
block=b'RGDB'+u32(32+len(entries))+u32(0)+u16(8)+u16(0)+u32(32+len(entries))+u16(len(nodes))+u16(len(nodes))+b'\0'*8+entries
header=b'CREG'+u16(0)+u16(1)+u32(32+len(nav))+u32(0)+u16(1)+u16(0)+u16(0)+u16(1)+b'\0'*8
reg=header+nav+block
(root/'system.dat').write_bytes(reg)
x=bytearray(reg); x[:4]=b'regf'; (root/'nt-hive.dat').write_bytes(x)
x=bytearray(reg); struct.pack_into('<I',x,32+32+16,32); (root/'cycle.dat').write_bytes(x)
x=bytearray(reg); struct.pack_into('<I',x,32+32+16,0xffffff00); (root/'out-of-bounds.dat').write_bytes(x)
(root/'truncated.dat').write_bytes(reg[:-12])
(root/'fixture-sha256.txt').write_text('\n'.join(hashlib.sha256(p.read_bytes()).hexdigest()+'  '+p.name for p in sorted(root.iterdir()) if p.is_file() and p.name!='fixture-sha256.txt')+'\n')
print('Generated synthetic CAB/CREG and 150 zlib DEFLATE cases:', root)
