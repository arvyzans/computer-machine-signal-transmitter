# Changelog

## Unreleased

- Added a 68-column ASCII fish with layered fins, scales and a fan tail. The installer picks the largest of three sizes that fits.

## v0.1.0-alpha.1

First source-only preview. See [release notes](RELEASE.md) before using live monitoring.

### reliability and repository maintenance

- Kept revocation available with malformed settings and protected valid backups from empty or incompatible databases.
- Rejected backward UTC timestamps, limited traffic exports to the selected window and made file publication atomic.
- Added regression tests, opt-in hardware checks, contribution templates, source staging and a managed Git history wrapper.

### GPLv3 and installer mascot

- Adopted GPL-3.0-only for original CMST work, replaced both installer illustrations with Pip and added the AHEasing notice.
- Reviewed terminal and dashboard dependencies separately and expanded SPDX evidence. Existing launchers require setup again to refresh their embedded art.

### shared protection

- Bound native radio access to a private authorized store and verified local counter scope.
- Added calibration consistency checks, transactional sample and event writes, bounded imports and worker queues, and verified backup replacement.
- Required a reviewed FTXUI source checkout and blocked packaging pending license review. See [verification and limits](docs/PROTECTION.md).

### current-directory installer

- Added a standalone cmst-installer launcher and per-directory installation, verification, repair and removal of ./cmst. The existing transtart installer remains available.

### hardware feasibility

- Added an authorized, non-recording diagnostic and one-shot local Wi-Fi traffic measurement with separate consent.
- Kept the terminal numeric and removed speculative motion labels. Previous recorded history remains unchanged.
- Moved the backup destination outside the source tree. Existing snapshots stay in place.
- Added synthetic counter and authorization tests, pinned the CI FTXUI revision and documented release blockers.

### local scientific dashboard

- Built a separate Qt Widgets dashboard and added the gui launcher. Terminal builds remain independent of Qt.
- Added authorized local route inspection, optional local traffic history, numeric CLI reporting and rate charts.
- Added waveform, EMA, normalization, variance, frequency spectrum and topology views. Simulation, file history and live readings retain distinct labels.
- Added offline topology history, explicit link evidence, device filters, replay, chart exports, session deletion and file comparison.
- Added paged database inspection and incremental CSV preview. Live calibration details now include observed read rate and timing. New live keys require recalibration.
- Added a terminal development ZIP with a checksum and original text artwork.
