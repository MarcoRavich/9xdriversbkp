#!/usr/bin/env python3
"""Build a freestanding ANSI PE32 binary with LLVM 17 or newer. No SDK needed."""
from pathlib import Path
import os
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parent
BUILD = ROOT / 'build'
BUILD.mkdir(exist_ok=True)

def find_tool(env, name):
    tool = os.environ.get(env) or shutil.which(name)
    if not tool:
        raise SystemExit(f'Missing {name}. Install LLVM and add it to PATH, or set {env}.')
    return tool

CLANG = find_tool('CLANG', 'clang')
LINK = find_tool('LLD_LINK', 'lld-link')
OBJDUMP = find_tool('LLVM_OBJDUMP', 'llvm-objdump')

def run(args):
    print(' '.join(map(str, args)), flush=True)
    subprocess.run(list(map(str, args)), check=True, cwd=ROOT)

DLLS = {
    'kernel32': '''GetProcessHeap HeapAlloc HeapFree ExitProcess GetModuleHandleA
GetLastError SetErrorMode GetVersionExA GetWindowsDirectoryA GetSystemDirectoryA
GetFullPathNameA GetShortPathNameA GetFileAttributesA CreateDirectoryA
CreateFileA ReadFile WriteFile GetFileSize GetFileTime SetFileTime CloseHandle
DeleteFileA FindFirstFileA FindNextFileA FindClose GetLocalTime CreateThread
InterlockedExchange MoveFileA FlushFileBuffers SetFilePointer GetCommandLineA'''.split(),
    'advapi32': 'RegOpenKeyExA RegCloseKey RegEnumKeyA RegQueryValueExA'.split(),
    'user32': '''RegisterClassA CreateWindowExA DefWindowProcA DestroyWindow
ShowWindow UpdateWindow EnableWindow SetWindowTextA GetWindowTextA
GetWindowTextLengthA SendMessageA PostMessageA GetMessageA TranslateMessage
DispatchMessageA IsDialogMessageA PostQuitMessage MessageBoxA LoadCursorA
LoadIconA AdjustWindowRect'''.split(),
    'gdi32': ['GetStockObject'],
    'ole32': ['CoInitialize', 'CoUninitialize', 'CoTaskMemFree'],
    'shell32': ['SHBrowseForFolderA', 'SHGetPathFromIDListA'],
}
libs = []
for dll, symbols in DLLS.items():
    deffile = BUILD / (dll + '.def')
    deffile.write_text('LIBRARY ' + dll + '.dll\nEXPORTS\n' + '\n'.join(symbols) + '\n', encoding='ascii')
    lib = BUILD / (dll + '.lib')
    run([LINK, '/lib', '/machine:x86', '/def:' + str(deffile), '/out:' + str(lib)])
    libs.append(lib)

objects = []
for source in ['core', 'sha256', 'platform', 'util', 'devices', 'backup', 'manifest', 'creg', 'inflate', 'media', 'options', 'actions', 'runner', 'main']:
    obj = BUILD / (source + '.obj')
    run([CLANG, '--target=i686-pc-windows-msvc', '-march=i386', '-mno-sse',
         '-mno-sse2', '-mno-mmx', '-O1', '-std=c99', '-ffreestanding',
         '-fno-builtin', '-fno-stack-protector', '-mno-stack-arg-probe',
         '-fno-unwind-tables', '-fno-asynchronous-unwind-tables',
         '-ffunction-sections', '-fdata-sections', '-Wall', '-Wextra',
         '-Werror', '-c', ROOT / 'src' / (source + '.c'), '-o', obj])
    objects.append(obj)

# Plain Windows export names map to stdcall-decorated object references.
# The calling convention remains stdcall; only the linker symbol is aliased.
aliases = set()
for obj in objects:
    text = subprocess.check_output([OBJDUMP, '-t', str(obj)], text=True)
    for match in re.finditer(r'\b(__imp__([A-Za-z][A-Za-z0-9_]*)@\d+)\b', text):
        decorated, plain = match.groups()
        aliases.add('/alternatename:' + decorated + '=__imp__' + plain)

run([LINK, '/machine:x86', '/entry:start', '/subsystem:windows,4.0',
     '/osversion:4.0', '/nodefaultlib', '/safeseh:no', '/dynamicbase:no',
     '/nxcompat:no', '/tsaware:no', '/largeaddressaware:no', '/fixed:no', '/timestamp:0',
     '/stack:262144,262144', '/heap:1048576,4096', '/opt:ref', '/opt:icf',
     '/out:' + str(ROOT / 'DRVSAVE.EXE'), *objects, *libs, *sorted(aliases)])
print('Built', ROOT / 'DRVSAVE.EXE')
