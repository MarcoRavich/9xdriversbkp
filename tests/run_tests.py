#!/usr/bin/env python3
"""Run portable core/engine tests on a POSIX host. This is not a Win9x runtime test."""
from pathlib import Path
import os
import re
import shutil
import subprocess

root = Path(__file__).resolve().parents[1]
build = root / 'build'
build.mkdir(exist_ok=True)
cc = os.environ.get('CC') or shutil.which('clang')
if not cc:
    raise SystemExit('Install Clang on a POSIX host, or set CC.')
flags = ['-std=c99', '-O1', '-g', '-fno-builtin', '-fsanitize=address,undefined']
engine = ['src/' + name + '.c' for name in
          ['core','sha256','platform','devices','backup','runner','util',
           'manifest','creg','inflate','media','options','actions']]
programs = {'test_core': ['src/core.c', 'tests/test_core.c']}
for name in ['test_integration','test_safety','test_advanced','test_faults','test_formats']:
    programs[name] = engine + ['tests/mock_win32.c', 'tests/' + name + '.c']
subprocess.run([os.environ.get('PYTHON', 'python3'), str(root/'tests/generate_fixtures.py')],check=True,cwd=root)
lines = [
    'DrvSave9x 1.1.0-rc1 - TEST AUTOMATICI',
    'Ambiente: host POSIX/Linux, codice C nativo, Clang con AddressSanitizer e UndefinedBehaviorSanitizer.',
    'NON e\' un test di esecuzione del PE32 su Windows 95/98/Me.',
    '',
]
assertions = 0
for name, sources in programs.items():
    args = [cc, *flags]
    if name != 'test_core':
        args.append('-DDRVSAVE_HOST_TEST')
    args += [str(root / s) for s in sources]
    args += ['-o', str(build / name)]
    subprocess.run(args, check=True, cwd=root)
    env = dict(os.environ, ASAN_OPTIONS='detect_leaks=1')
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
    lines += [name + ':', result.stdout.strip(), result.stderr.strip(), '']
result = subprocess.run([os.environ.get('PYTHON', 'python3'),
                         str(root/'tests/test_cab_interop.py')],
                        text=True, capture_output=True, cwd=root)
print(result.stdout, end='')
if result.returncode:
    print(result.stderr, end='')
    raise SystemExit('Independent CAB interoperability test failed.')
lines += ['test_cab_interop (libreria del solo host di test):', result.stdout.strip(), '']
lines += [
    f'Totale suite C: {assertions} asserzioni; nessun errore rilevato dai sanitizer.',
    'Input anomali/mutati deterministici: 44000; non sono una prova esaustiva.',
    '',
    'Copertura delle suite C:',
    '- INF: commenti, virgolette, continuazioni, sezioni duplicate, Strings e cicli.',
    '- CopyFiles @/sezioni, nomi origine/destinazione, SourceDisksFiles/Names.',
    '- Include/Needs/LayoutFile/CopyINF; esclusione dei rami NT nel fallback.',
    '- PCI/USB, gruppi condivisi, classi non associate e filtri classe/fornitore/ID.',
    '- Missing, omonimi ambigui e priorita dei percorsi DestinationDirs esatti.',
    '- CSV: neutralizzazione dei principali prefissi di formula.',
    '- SHA-256: vettori noti e hashing per blocchi; sorgente mutata durante copia.',
    '- Manifest: formato, percorsi relativi, limiti, duplicati e troncamenti.',
    '- Verifica: backup spostati, file alterati/mancanti/inattesi e stato parziale.',
    '- Confronto: aggiunte/rimozioni/modifiche, identita per chiave di classe.',
    '- Preparazione: verifica, filtro, rifiuto parziali, diagnostica originale, Hardware ID.',
    '- Errori simulati di scrittura/flush/rinomina; conservazione WRK e marker.',
    '- Collisioni senza sovrascrittura, cancellazione e pulizia dei file parziali.',
    '- Protezione sorgenti anche con alias 8.3, traversamenti e log preesistente.',
    '- CLI: opzioni, virgolette, combinazioni non valide e codici di uscita.',
    '- DEFLATE: 150 casi prodotti da zlib, stored/fixed/dynamic e dizionario 32 KiB.',
    '- CAB sintetici stored/MSZIP: offset, blocchi multipli, reserve e checksum.',
    '- CAB danneggiati, formati non supportati, nomi pericolosi e omonimi.',
    '- CREG sintetico: chiavi/valori, Enum/Class, rimappatura e backup offline.',
    '- 20000 INF + 10000 DEFLATE + 4000 CREG + 5000 CAB + 5000 manifest mutati.',
    '',
    'Limiti:',
    'Le API Windows, il registro live e gli errori I/O sono simulati su POSIX.',
    'CREG e CAB sono fixture sintetiche; CREG non verificato su SYSTEM.DAT reale.',
    'Il test libarchive, se disponibile, convalida indipendentemente i CAB sintetici;',
    'non introduce libarchive o zlib nel programma Windows.',
    'NON verificati: loader reale Win9x, GUI/dialoghi, FAT reale, driver in uso,',
    'prestazioni e memoria su hardware storico, reinstallazione, interruzione elettrica.',
    'Il numero di asserzioni non misura la copertura di tutti i rami.',
]
text = '\n'.join(x for x in lines if x is not None).replace('\r\n', '\n') + '\n'
(root / 'TESTS.TXT').write_bytes(text.replace('\n', '\r\n').encode('ascii'))
