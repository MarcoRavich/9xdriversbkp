#!/usr/bin/env python3
"""Build a freestanding ANSI PE32 binary with LLVM or GNU tools. No SDK needed."""
from pathlib import Path
from tools.icon_resource import write_icon_object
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
if sys.argv[1:] not in ([], ['--gnu']):
    raise SystemExit('Usage: python build.py [--gnu]')
gnu = sys.argv[1:] == ['--gnu']
if gnu:
    cc = find_tool('CC', 'gcc')
    link = find_tool('LD', 'ld')
else:
    cc = find_tool('CLANG', 'clang')
    link = find_tool('LLD_LINK', 'lld-link')
    objdump = find_tool('LLVM_OBJDUMP', 'llvm-objdump')

objects = []
for source in sorted((ROOT / 'src').glob('*.c')):
    obj = BUILD / (source.stem + '.obj')
    if gnu:
        target = ['-m32', '-fleading-underscore', '-mpreferred-stack-boundary=2',
                  '-mincoming-stack-boundary=2', '-fno-pic', '-fno-pie',
                  '-fno-ident', '-fno-merge-constants', '-DGNU_PE_BUILD',
                  '-Wno-misleading-indentation']
    else:
        target = ['--target=i686-pc-windows-msvc', '-mno-stack-arg-probe',
                  '-ffunction-sections', '-fdata-sections']
    run([cc, *target, '-march=i386', '-mno-sse', '-mno-sse2', '-mno-mmx',
         '-Os', '-std=c99', '-ffreestanding', '-fno-builtin', '-fno-stack-protector',
         '-fno-unwind-tables', '-fno-asynchronous-unwind-tables', '-Wall', '-Wextra',
         '-Werror', '-c', source, '-o', obj])
    objects.append(obj)

libs = []
for dll, symbols in DLLS.items():
    deffile = BUILD / (dll + '.def')
    deffile.write_text('LIBRARY ' + dll + '.dll\nEXPORTS\n' + '\n'.join(symbols) + '\n', encoding='ascii')
    lib = BUILD / (dll + '.lib')
    if gnu:
        # GNU ld can emit an import library from an export definition. All
        # placeholder exports are build-time only. Only the import thunks link.
        empty = BUILD / 'empty.o'
        if not libs:
            run([find_tool('AS', 'as'), '--32', '-o', empty, os.devnull])
        run([link, '-mi386pe', '--dll', '-e', '0', '--no-insert-timestamp', empty, deffile,
             *['--defsym=_' + name + '=0' for name in symbols],
             '--out-implib', lib, '-o', BUILD / (dll + '.stub')])
    else:
        run([link, '/lib', '/machine:x86', '/def:' + str(deffile), '/out:' + str(lib)])
    libs.append(lib)

resource = BUILD / 'icon.obj'
write_icon_object(ROOT / 'assets' / '9xdriversbkp.ico', resource)
exe = ROOT / '9xdriversbkp.exe'
if gnu:
    run([link, '-mi386pe', '-e', '_start', '--subsystem', 'windows:4.0',
         '--major-os-version', '4', '--minor-os-version', '0', '--disable-dynamicbase',
         '--disable-nxcompat', '--disable-large-address-aware', '--enable-reloc-section',
         '--no-insert-timestamp', '--stack', '262144,262144', '--heap', '1048576,4096',
         '--strip-all', '-o', exe, *objects, resource, *libs])
else:
    aliases = set()
    for obj in objects:
        symbols = subprocess.check_output([objdump, '-t', str(obj)], text=True)
        for match in re.finditer(r'\b(__imp__([A-Za-z][A-Za-z0-9_]*)@\d+)\b', symbols):
            decorated, plain = match.groups()
            aliases.add('/alternatename:' + decorated + '=__imp__' + plain)
    run([link, '/machine:x86', '/entry:start', '/subsystem:windows,4.0',
         '/osversion:4.0', '/nodefaultlib', '/safeseh:no', '/dynamicbase:no',
         '/nxcompat:no', '/tsaware:no', '/largeaddressaware:no', '/fixed:no', '/timestamp:0',
         '/stack:262144,262144', '/heap:1048576,4096', '/opt:ref', '/opt:icf',
         '/out:' + str(exe), *objects, resource, *libs, *sorted(aliases)])
print('Built', exe)
