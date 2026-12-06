1.2.0-rc2 (2026-12-06)

- Extended optional snapshot coverage to VMM32 overrides, SYS drivers in both Windows driver directories and additional IOSUBSYS extensions. Added /snapshot-config for verbatim INI copies. Both modes support offline sources.
- A requested snapshot can complete with a partial status when no driver groups match.
- Added the DOS device name CLOCK$ to the path checks and reject the device file attribute in checked paths.
- Consolidated report handling, work-folder finalization and manifest-based device selection. Preserved the recorded Enum/class origin even when a hardware ID is missing.
- Replaced per-job and per-file transfer buffer allocation with one 16 KiB worker buffer for verified copies and hashing. See docs/WIN32-REVIEW.md for the comparison and scope decisions.

1.2.0-rc1 (2026-12-04)

- Renamed the application and executable to 9xdriversbkp. Adopted GPL-3.0-only for the distribution and retained the original MIT notice.
- Added opt-in archival backup of VMM32.VXD and immediate PDR, MPD and VXD files under IOSUBSYS. The GUI and /snapshot share the same verified copy path, progress, cancellation and result reporting.
- Translated the interface, CLI, generated reports and documentation into English. Added a version 2 manifest writer and retained version 1 input support.
- Combined destination CRC32 and SHA-256 verification into one reread, reused the transfer buffer and replaced the bitwise CRC loop with a 64-byte lookup table. Source revalidation remains enabled.
- Added component checks for reparse points, embedded the supplied icon, and added coverage for snapshot selection, partial results, offline sources, restore exclusion and legacy manifests.

1.1.0-rc1 (2026-12-03, DrvSave9x)

Introduced driver-group selection, portable manifests, verification, comparison, staged manual restore, CLI operations, media recovery, read-only experimental CREG support and host fault-injection tests.
