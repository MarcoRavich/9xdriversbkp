#!/usr/bin/env python3
"""Read our synthetic CAB corpus with an independent, host-only library.
libarchive is never linked to or shipped with 9xdriversbkp.exe.
"""
from pathlib import Path
import ctypes as c
import ctypes.util

root = Path(__file__).resolve().parents[1] / 'build' / 'fixtures'
name = ctypes.util.find_library('archive')
if not name:
    print('SKIP: optional libarchive CAB interoperability check (library unavailable).')
    raise SystemExit(0)
lib = c.CDLL(name)
for name, restype, args in [
    ('archive_read_new', c.c_void_p, []),
    ('archive_read_support_format_cab', c.c_int, [c.c_void_p]),
    ('archive_read_open_filename', c.c_int, [c.c_void_p,c.c_char_p,c.c_size_t]),
    ('archive_read_next_header', c.c_int, [c.c_void_p,c.POINTER(c.c_void_p)]),
    ('archive_read_data', c.c_ssize_t, [c.c_void_p,c.c_void_p,c.c_size_t]),
    ('archive_error_string', c.c_char_p, [c.c_void_p]),
    ('archive_entry_pathname', c.c_char_p, [c.c_void_p]),
    ('archive_read_free', c.c_int, [c.c_void_p]),
    ('archive_version_string', c.c_char_p, []),
]:
    f=getattr(lib,name); f.restype=restype; f.argtypes=args

def extract(path):
    archive=lib.archive_read_new()
    if not archive:
        raise MemoryError('archive_read_new')
    try:
        if lib.archive_read_support_format_cab(archive) < 0:
            raise RuntimeError('CAB support unavailable in host libarchive')
        if lib.archive_read_open_filename(archive, str(path).encode(), 10240) < 0:
            raise ValueError(lib.archive_error_string(archive))
        files={}; entry=c.c_void_p(); buffer=c.create_string_buffer(65536)
        while True:
            status=lib.archive_read_next_header(archive,c.byref(entry))
            if status==1:
                return files
            if status < 0:
                raise ValueError(lib.archive_error_string(archive))
            filename=lib.archive_entry_pathname(entry).decode('ascii').replace('\\','/')
            if filename in files:
                raise ValueError('duplicate fixture member')
            data=bytearray()
            while True:
                size=lib.archive_read_data(archive,buffer,len(buffer))
                if size<0:
                    raise ValueError(lib.archive_error_string(archive))
                if not size:
                    break
                data.extend(buffer.raw[:size])
            files[filename]=bytes(data)
    finally:
        lib.archive_read_free(archive)

expected={'prefix.txt':b'OFFSET-PREFIX'*19,
          'media/bin/payload.vxd':(root/'payload.bin').read_bytes(),
          'empty.sys':b''}
for name in ['stored','mszip','fixed','reserved']:
    actual=extract(root/(name+'.cab'))
    if actual!=expected:
        raise AssertionError('CAB interoperability mismatch: '+name)
try:
    extract(root/'checksum-bad.cab')
except ValueError:
    pass
else:
    raise AssertionError('corrupt CAB checksum accepted by host oracle')
print('PASS: independent '+lib.archive_version_string().decode()+
      ' read 4 CAB variants / 12 members byte-for-byte; corrupt checksum rejected.')
