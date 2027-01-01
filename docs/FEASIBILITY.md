# CMST hardware and read-only network feasibility

Local evaluation on 2027-01-01, starting at Git commit `4d35e74`. The shell was sandboxed. This is a developer assessment, not a hardware certification.

## Hardware and network results

| Check | Result | Evidence and interpretation |
|---|---|---|
| macOS and architecture | PASS | sw_vers reported 27.3.1 build 26C91. uname and file identified arm64 and an ARM64 Mach-O executable. |
| Mac model | PASS | The native hardware command returned MacBookPro17,1 in a restricted test home. |
| Memory | UNKNOWN | Shell sysctl queries were denied. No RAM or performance claim. |
| Database and local grant | PASS | SQLite 3.54.0 opened schema 2 read-only, quick_check returned ok and an existing Wi-Fi grant was present. No grant was changed. |
| Wi-Fi enumeration | WARNING | CoreWLAN returned an empty interfaces array. |
| Default interface | FAIL | The default interface had no usable name. The probe exited 1. The cause is unknown. This does not establish that the Mac lacks a radio. |
| Association, local address, path, gateway and connectivity | UNKNOWN | No usable link. No internet request or router login was attempted. |
| Native RSSI, stability and observed poll rate | UNKNOWN | Zero usable samples. No valid duration for throughput and no hardware timestamp. |
| CSI amplitude or phase | UNSUPPORTED | No verified provider is implemented. No inference about hardware outside this build. |
| Local interface octets | UNKNOWN | Darwin IFMIB code compiled. Separate one-time consent was not received and no live counters were read. |
| Router compatibility | UNKNOWN | No model, authenticated management interface or read-only permission supplied. |
| Client list, router WAN and per-device counters | UNSUPPORTED | No provider in this build. No router query, discovery sweep, peer probing or fabricated graph. |
| Release licensing | UNKNOWN | See [inventory](../DEPENDENCIES.md). No release approval. |

## Reproduction and interpretation

From the project root, run `./build/cmst doctor --feasibility` in a normal Terminal. Use `./build/cmst authorize grant` only if you approve the displayed Wi-Fi scope. Use `./build/cmst authorize revoke` to revoke. Respect macOS denials. The diagnostic checks the existing local grant before accessing Wi-Fi and between samples. It never calls the ordinary retention or diagnostic logging path.

The [Apple CoreWLAN RSSI API](https://developer.apple.com/documentation/corewlan/cwinterface/rssivalue()) returns an aggregate reading. The local SDK header documents zero for failure or non-association. CMST requires channel metadata and a finite value in [-127, 0) dBm. The probe requests 21 polls with 250 ms sleeps, measures elapsed monotonic time and computes (count − 1) / elapsed. It reports observed changes separately. Repeated readings cannot distinguish constant power from a cached measurement. The 6 dB span warning is a heuristic, not a validated stability criterion.

For a local traffic check run `./build/cmst traffic`. Type `allow` only if you consent to this invocation. The tool reads the powered default Wi-Fi name and two IFMIB general records with 64-bit octet counters. It uses actual elapsed seconds. For each direction the average bit rate is eight times the byte delta divided by elapsed time. It rejects missing records, down interfaces, changed names or indices, decreasing counters and nonpositive intervals. A reset followed by recovery past the old value between reads can escape detection. This is interface accounting, including local traffic. There is no packet capture, LAN-wide accounting, WAN estimate or per-device attribution. [RFC 2863](https://www.rfc-editor.org/rfc/rfc2863) is a possible reference for a future separately authorized router provider. CMST does not use SNMP here.

## Build, tests and security

- Apple Clang 21.0.0, Command Line Tools SDK 27.3, CMake 4.5.2, Release, C++20 and Objective-C++. The local build succeeded. Full Xcode was unavailable. No new dependencies installed. A negative configuration test rejected a mismatched FTXUI license file. The SPDX inventory passed JSON parsing and internal identifier checks only.
- All 10 CTest suites passed. Engine, CLI, alerts, readiness, terminal, feasibility, Zsh and Fish installation, security and backup. Counter tests use synthetic inputs including 15,000,000 bytes over five seconds yielding 24,000,000 bit/s. This is not measured network traffic.
- ASan and UBSan runs of the engine and feasibility test executables exited successfully. No ThreadSanitizer, long-duration, hardware-in-loop, independent security or full license audit performed.
- Restricted-mode tests rejected missing grants and denied traffic consent and compared the test database before and after. [Security assessment](../SECURITY.md) lists outstanding controls.
- Isolated SQLite backup and restore passed. A temporary home verified creation of the new destination with a mode 0600 snapshot. A real backup to the new Application Support location failed under sandbox restrictions. The existing daily schedule is not proof of a successful backup. Run `python3 -I backup.py` in a permitted local Terminal and verify the result before relying on it. Old workspace snapshots were not deleted or moved.
- The installed transtart copy and previous ZIP were not updated. Use the local build for these checks.

## Next decision

Repeat the probe on an authorized Mac with an associated Wi-Fi interface outside this sandbox. Validate repeated polling under stable and interrupted links, consent revocation during sampling, and local counters against a simultaneous OS reading. Establish timing uncertainty and reset behavior before continuous recording. Identify the router model and available read-only documentation before any router work. Resolve packaging and licensing blockers before distribution. GUI charts, discovery, traffic history, location estimation, communication services and defensive services remain outside this phase.
