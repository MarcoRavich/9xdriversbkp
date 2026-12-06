9xdriversbkp 1.2.0-rc2

Recover driver files from Windows 95, 98, 98 SE and Me installations. The portable Windows executable inventories driver groups, reconstructs the parts of INF packages it can resolve, and can archive selected legacy system drivers separately. Run `9xdriversbkp.exe` without arguments to open the English graphical interface.

This is a release candidate. The engine has been tested on Linux with simulated Win32 and registry APIs. The executable has been inspected statically. Operation on real or virtual Windows 9x and successful driver reinstallation still require testing.

Getting started

1. Choose “Back up drivers from this PC or an offline source”. Set the destination to a separate folder such as `C:\DRVBAK`. Use a location outside the Windows tree, installation media and offline sources.
2. Use “Scan / Preview” to view driver groups. Filter by class or reported provider and use Ctrl or Shift to select entries. A group can represent several devices sharing a class key. Running without a preview uses the active filters.
3. In “Sources / Options”, set “Archival snapshot” to “Driver files” or “Driver files and Windows INI files” if needed. Select “Run”. “Cancel” stops copying while allowing the program to write reports and hash retained files.
4. Open the numbered result folder and read `STATUS.TXT`, `SUMMARY.TXT` and `FILES.CSV`. To verify a moved backup, select the entire numbered folder as Backup A.

Archival snapshot

By default a backup only reconstructs selected INF packages. Choose one of the following backup switches, or the corresponding entry in the graphical interface.

| GUI selection | CLI switch | Additional files |
| --- | --- | --- |
| Off | Omit both switches | None |
| Driver files | `/snapshot` | Driver files listed below |
| Driver files and Windows INI files | `/snapshot-config` | Same drivers plus `SYSTEM.INI`, `WIN.INI` and `PROTOCOL.INI` when present in the selected Windows folder |

All archived paths are relative to the selected Windows installation. For example, an offline source of `D:\COPY\WINDOWS` supplies files from that tree. Each file retains its relative path under `SNAPSHOT\`.

| Source | Files selected |
| --- | --- |
| `SYSTEM\VMM32.VXD` | The entire file |
| `SYSTEM\IOSUBSYS\` | Direct files ending in .PDR, .MPD, .VXD, .386, .SYS or .MIN |
| `SYSTEM\VMM32\` | Direct .VXD and .386 files |
| `SYSTEM\DRIVERS\` and `SYSTEM32\DRIVERS\` | Direct .SYS files |

Extension matching ignores case. Collection skips nested directories. A missing VMM32.VXD or unavailable IOSUBSYS folder gives a partial result. The other driver folders and the three INIs can be absent on a particular installation. An access error, special file exclusion or failed copy is reported. INI files are kept verbatim for manual reference and may contain paths, network or application settings. The collector does not interpret their commands or look up referenced programs.

If no driver group matches the selection, a requested snapshot still runs after source initialization. The result is partial (exit 2) and the summary shows zero selected packages. With snapshots off, an empty selection remains an error. Cancellation retains previously verified files. A file that fails copying or verification is removed if the filesystem permits it.

Progress identifies the current file. FILES.CSV records snapshot entries with driver ID 0 and section SNAPSHOT. The summary counts archived files and failures. The portable manifest covers every retained snapshot file by relative path, size and SHA-256. Verification checks these files, including after relocation. Comparison reports differences in driver packages. Restore preparation stages only selected packages and available diagnostic reports. Snapshot files are never offered for automatic installation. The snapshot is a set of individual copies and does not freeze a running installation.

Command line

```bat
9xdriversbkp.exe /list /out C:\INVENT
9xdriversbkp.exe /backup /out C:\DRVBAK /snapshot /log C:\LOGS\backup01.txt
9xdriversbkp.exe /backup /offline D:\COPY\WINDOWS /offline-os 98 /out E:\OFFBAK /snapshot-config
9xdriversbkp.exe /backup /out E:\DRVBAK /media D:\WIN98 /ids 1,3
9xdriversbkp.exe /verify /input C:\DRVBAK\BAK0001 /log C:\LOGS\verify01.txt
9xdriversbkp.exe /compare /input C:\DRVBAK\BAK0001 /other C:\DRVBAK\BAK0002 /out C:\DIFF
9xdriversbkp.exe /prepare /input C:\DRVBAK\BAK0001 /out C:\STAGED /class Media
```

Use absolute paths and quote paths containing spaces. The program writes to reports or a new external log. In COMMAND.COM use START /WAIT when the caller must wait for completion. Use /help for the option list.

| Exit code | Meaning |
| --- | --- |
| 0 | Success, or comparison found no differences |
| 1 | Verified comparison found differences |
| 2 | Partial result, warnings or preparation refused for a partial source |
| 3 | Operation, format or integrity error |
| 4 | Cancelled |
| 5 | Invalid options, paths, selection or existing external log |
| 6 | Unsupported host for live backup or inventory |

Output and recovery

| Output | Contents |
| --- | --- |
| `Dn\PACKAGE` | Original INFs and recovered payloads in the reconstructed source layout |
| `Dn\AMBIG` | Unresolved candidates with the same filename |
| `RECOVERY` | Candidate files recovered from installation media and provenance records |
| `DEVICES.CSV`, `DRIVERS.CSV` | Device associations, hardware IDs, metadata and group outcomes |
| `FILES.CSV`, `LOG.TXT` | File requests, source paths, results, CRC32 and diagnostics |
| `MANIFEST.DSV` | Package metadata, relative paths, file sizes and SHA-256 values |

Each run reserves a fresh number. BAK, PAR, INT and ERR identify complete, partial, cancelled and failed backups. PRE stages a manual restore, CMP contains comparison reports and LST contains an inventory. WRK and its WORKING.TXT marker identify unfinished work. New backups use version 2 of the DS9X manifest. This release also reads version 1 from DrvSave9x 1.1.0-rc1. Earlier backups without a manifest require manual recovery.

A complete result means that the recognized requests finished without reported issues. Setup may still need the Windows CD, vendor files or a matching hardware revision. A checksum confirms agreement with the manifest, which is unsigned. Keep an independent copy. Reports can contain serial numbers, hardware identifiers and local paths.

The parser follows recognized CopyFiles, Include, Needs, CopyINF, LayoutFile, DestinationDirs and SourceDisks directives. Name-only matches and media recovery are flagged for review. Up to eight media folders can supply loose files or single-volume stored/MSZIP CABs. LZX, Quantum, multipart CAB, SZDD/KWAJ and extraction of individual modules from VMM32.VXD are unsupported. Provider filtering uses the reported text and does not verify signatures.

For an offline source use a consistent copy of the Windows tree and SYSTEM.DAT. The read-only CREG 1.0 reader is experimental. Use /registry for a different file and /original-windows to supply the original Windows path if detection fails. Class and provider filters use text matches. /ids selects run-local IDs. /no-orphans omits unassociated class entries.

To stage a partial backup, first review the source reports, then use /prepare with /allow-partial. An integrity failure blocks staging. RESTORE.TXT, RESTORE.CSV and PREPFILE.CSV describe the prepared files and matching hardware IDs. Test one device at a time on a disposable clone, with matching hardware and OS.

Limits include ANSI paths of up to 259 characters, an output base of up to 140 characters, 4,096 driver groups, 60,000 indexed Windows files and a 60,000-file manifest. The program checks existing reparse components and output aliases before use. Keep the source and output trees under your control throughout a run. Free space, removable media and concurrent path changes can affect results.

Build and validation

The release ZIP contains the executable and its corresponding C sources, icon, build scripts and tests. The Windows application requires no installer, Python, compiler runtime or .NET. Rebuild instructions and recorded checks are included below.

- [Build instructions](docs/BUILD.md)
- [Manual Windows 9x acceptance procedure](docs/ACCEPTANCE.md)
- [Static audit of the supplied executable](AUDIT.TXT)
- [Host test results](TESTS.TXT)
- [Executable checksum](SHA256SUMS)
- [Release notes](CHANGELOG.md)
- [Comparison with the Win32 reference implementation](docs/WIN32-REVIEW.md)
- [Format references](docs/REFERENCES.md)

License

9xdriversbkp is distributed under the GNU General Public License, version 3 only (SPDX identifier GPL-3.0-only). The original MIT copyright and permission notice for DrvSave9x is retained. The program's license applies to the distributed software. Files recovered from a Windows installation or vendor media retain their own licensing terms. [LICENSE](LICENSE) and [third-party notices](THIRD-PARTY-NOTICES.txt).
