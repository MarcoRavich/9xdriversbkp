1.2.0-rc1 (2026-12-04)

- Renamed the application and executable to 9xdriversbkp. Adopted GPL-3.0-only for the distribution and retained the original MIT notice.
- Added opt-in archival backup of VMM32.VXD and immediate PDR, MPD and VXD files under IOSUBSYS. The GUI and /snapshot share the same verified copy path, progress, cancellation and result reporting.
- Translated the interface, CLI, generated reports and documentation into English. Added a version 2 manifest writer and retained version 1 input support.
- Combined destination CRC32 and SHA-256 verification into one reread, reused the transfer buffer and replaced the bitwise CRC loop with a 64-byte lookup table. Source revalidation remains enabled.
- Added component checks for reparse points, embedded the supplied icon, and added coverage for snapshot selection, partial results, offline sources, restore exclusion and legacy manifests.

1.1.0-rc1 (2026-12-03, DrvSave9x)

Introduced driver-group selection, portable manifests, verification, comparison, staged manual restore, CLI operations, media recovery, read-only experimental CREG support and host fault-injection tests.
