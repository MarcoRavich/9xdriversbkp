#!/usr/bin/env python3
"""Run portable core/engine tests on a POSIX host. This is not a Win9x runtime test."""
from pathlib import Path
import os
import re
import shutil
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
build = root / 'build'
build.mkdir(exist_ok=True)
cc = os.environ.get('CC') or shutil.which('clang') or shutil.which('gcc')
if not cc:
    raise SystemExit('Install Clang or GCC with sanitizers, or set CC.')
flags = ['-std=c99', '-O1', '-g', '-fno-builtin', '-fsanitize=address,undefined']
engine = ['src/' + name + '.c' for name in
          ['core','sha256','platform','devices','backup','snapshot','runner','util',
           'manifest','creg','inflate','media','options','actions']]
programs = {'test_core': ['src/core.c', 'tests/test_core.c']}
for name in ['test_integration','test_safety','test_advanced','test_faults','test_formats']:
    programs[name] = engine + ['tests/mock_win32.c', 'tests/' + name + '.c']
subprocess.run([sys.executable, str(root/'tests/generate_fixtures.py')],check=True,cwd=root)
lines = [
    '9xdriversbkp 1.2.0-rc1 - host test results',
    subprocess.check_output([cc, '--version'], text=True).splitlines()[0],
    'Native POSIX engine tests with simulated Win32 APIs, ASan and UBSan.',
    'ASAN_OPTIONS=' + os.environ.get('ASAN_OPTIONS', 'detect_leaks=1'),
    '',
]
assertions = 0
for name, sources in programs.items():
    args = [cc, *flags]
    if name != 'test_core':
        args.append('-DDRIVERBKP_HOST_TEST')
    args += [str(root / s) for s in sources]
    args += ['-o', str(build / name)]
    subprocess.run(args, check=True, cwd=root)
    env = dict(os.environ, ASAN_OPTIONS=os.environ.get('ASAN_OPTIONS', 'detect_leaks=1'), UBSAN_OPTIONS='halt_on_error=1')
    result = subprocess.run([str(build / name)], text=True, capture_output=True, env=env, cwd=root)
    if result.returncode:
        print(result.stdout, end=''); print(result.stderr, end='')
        raise SystemExit(f'{name} failed: {result.returncode}')
    match = re.search(r'PASS:\s*(\d+)\s+assertions|PASS:\s*(\d+)\s+(?:integration|safety|advanced|fault-injection)[^\n]*assertions', result.stdout)
    if not match:
        raise SystemExit('Missing assertion count in ' + name)
    assertions += int(next(x for x in match.groups() if x is not None))
    print(result.stdout, end='')
    if result.stderr:
        print(result.stderr, end='')
    lines += [name + ':', result.stdout.strip().splitlines()[0], result.stderr.strip(), '']
result = subprocess.run([sys.executable,
                         str(root/'tests/test_cab_interop.py')],
                        text=True, capture_output=True, cwd=root)
print(result.stdout, end='')
if result.returncode:
    print(result.stderr, end='')
    raise SystemExit('Independent CAB interoperability test failed.')
lines += ['Host-only CAB interoperability:', result.stdout.strip(), '',
          f'Passed {assertions} C assertions with the sanitizers enabled.',
          'Not tested here: PE execution on Windows 9x, GUI, FAT and driver installation.']
(root / 'TESTS.TXT').write_bytes(('\r\n'.join(lines)+'\r\n').encode('ascii'))
print(lines[-2])
