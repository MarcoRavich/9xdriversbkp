Win32 reference review, 2026-12-06

The comparison uses the @zezba9000's [Windows Driver Backup \ Legacy Platform \ Win32](https://github.com/zezba9000/WindowsDriverBackup/tree/main/Legacy%20Platforms/Win32) git: it contains Collect.c, Win32Drv.c, Win32Drv.h, WIN32.bat, WIN32DRV.EXE and README.md. A matching upstream commit and license could not be established.
This release implements the selected behaviors independently and includes no files from that git.

The supplied PE identifies itself as an i386 Windows console application with subsystem version 4.0. Its [README](https://github.com/zezba9000/WindowsDriverBackup/blob/main/Legacy%20Platforms/Win32/README.md) and OS-detection code target Windows 95/98/Me, NT 4.0 and Windows 2000. This assessment used the source and PE headers. Native execution of that binary was outside the checks performed here.

| Area | Behavior in the git | Decision for 9xdriversbkp |
| --- | --- | --- |
| Finding driver files | Collect.c walks predefined folders and follows names found in OEM INF files, registry values and startup configuration. Several directories are collected recursively. | Added direct VMM32 overrides, SYS driver directories and additional IOSUBSYS extensions to the opt-in snapshot. The explicitly selected Windows tree supplies both live and offline files. Package reconstruction still uses INF directives and source layout. |
| Startup configuration | Copies SYSTEM.INI, WIN.INI, PROTOCOL.INI, CONFIG.SYS and AUTOEXEC.BAT and attempts to resolve referenced drivers and commands. | Added a separate opt-in mode to keep the three Windows-local INIs verbatim. DOS boot files may reside on a different volume, and an offline Windows folder does not identify that volume. Boot-drive guessing, environment expansion and host PATH searches would make source attribution unreliable. |
| Missing package metadata | Builds a list of installed files without requiring reconstructed INF packages. | A requested snapshot can run when no driver group matches. This produces a partial archive with an explicit diagnostic. Offline mode still needs a valid registry source to identify the installation. |
| Archive and verification | WIN32.BAK stores absolute file paths, sizes, attributes, timestamps and registry records. Restore validates the record stream and the recorded Windows version and installation path. The format has no stored per-file digest. | Retained the portable directory layout, per-file SHA-256 manifest, source reread, exit codes, cancellation and staging of selected packages. No conversion between WIN32.BAK and MANIFEST.DSV is provided. |
| Applying a restore | Win32Drv.c can write live system files and registry values and queue locked replacements for restart. | Restore preparation continues to write into a new staging folder. It never schedules a live replacement or imports registry settings. |
| Target systems | Collect.c branches between 9x and NT driver registry layouts. | Live inventory and backup remain scoped to Windows 95/98/Me. NT 4.0 and 2000 would require their own package discovery and runtime acceptance tests. |
| Paths | Checks reserved DOS stems, device attributes and reparse points. | Added CLOCK$ and the device attribute to the relevant checks while retaining source and destination ancestor checks. |

Source simplification

The reference has two C translation units and uses the Open Watcom headers and C library. Its console command exposes two operations. 9xdriversbkp also provides a GUI, offline CREG, CAB recovery, reconstruction, verification, comparison and staged restore. These have separate testable boundaries.

The new implementation uses one report creation/close path and one finalization path for numbered output folders. Backup and preparation write a manifest before publication. List and comparison produce reports only. A single conversion now loads device selections for preview and preparation. The copy and digest code share a private 16 KiB buffer owned by the single worker. This removes allocation and cleanup from the per-file hash loop and keeps the existing source and destination verification passes.

The original embedded icon and GPL-3.0-only distribution are retained. The static audit, host suite results and remaining native acceptance work are recorded in [AUDIT.TXT](https://github.com/MarcoRavich/9xdriversbkp/blob/main/AUDIT.TXT), [TESTS.TXT](https://github.com/MarcoRavich/9xdriversbkp/blob/main/TESTS.TXT) and [docs/ACCEPTANCE.md](https://github.com/MarcoRavich/9xdriversbkp/blob/main/docs/ACCEPTANCE.md).
