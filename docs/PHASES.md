# Engineering status · local development only

Status reflects checks performed on this workspace. No release is certified. The earlier [feasibility assessment](FEASIBILITY.md) describes the initial command-line build.

| Phase | Implemented | Remaining evidence or work |
|---|---|---|
| 01 Foundation | Recoverable local history, CMake, policy, dependency inventory | Full transitive provenance and license clearance |
| 02 Hardware | CoreWLAN, Network.framework and interface-counter adapters | The environment reported zero Wi-Fi interfaces. No native RSSI cadence, stability or live counter measurements verified. CSI has no provider. |
| 03 Security | Grant and revoke, separate traffic consent, read-only probe, permission checks, protected exports | Account-level boundary, no encryption, app integrity verification, independent audit or complete granular permissions. Native backup destination still needs a successful run outside this sandbox. |
| 04 Network | Local route snapshot, explicit offline registry and filtering | No authorized router model, API, lease feed or paired clients. No active discovery. |
| 05 Traffic | Local interface deltas, totals, history, CSV and JSON, PNG and SVG charts | Router WAN, LAN totals, device ranking, traffic-file import and validated anomaly thresholds unavailable |
| 06 GUI | Five adjustable Qt panels, background acquisition, source labels, rendering tests | macOS Cocoa interaction and accessibility review on target hardware. Alpha frameworks are development only. |
| 07 Topology | Pan, zoom, selection, logical route, evidence labels, offline replay and export | No automatic peer association or persistent live address registry |
| 08 Processing | Rolling features, timing, calibration details, RSSI variation spectrum | Controlled physical measurements and error analysis |
| 09 Disturbance | Threshold onset, duration and event inspector | No validated obstruction, identity, presence, confidence or position estimate |
| 10 Storage | SQLite transactions, CSV streaming preview, bounded JSON, comparisons, paging, exports, deletion | Full streaming import, session archive, native folder migration and complete backup lifecycle |
| 11 Terminal | Numeric administration, devices, topology, traffic, gui and existing signal workflows | Installed standalone command requires a sibling app for GUI launch |
| 12 Communication | Disabled, no service or listener | Requires stable monitoring, separate authorization and security design |
| 13 Defensive environment | Disabled, outside production | Requires independent authorization and verified isolation. No honeypot implemented. |
| 14 Release | Local ARM64 builds, checksum, development CLI ZIP and installer tests | Approved project license, verified stable Qt, deployment, signing, notarization, performance and long-duration testing, full security review |

## Verification

- All 12 CTest suites passed with the GUI enabled. The independent clean terminal build passed all 11 non-GUI suites. The two local terminal binaries matched byte for byte.
- Offscreen rendering covered the six views, signal simulation start and stop, opening a CSV without import, PNG and SVG output, a synthetic spectrum peak, timeline inspection, topology JSON round-trip and invalid edge rejection. A separate idle launch created no observations, grant or session in an isolated home.
- An existing transtart and the new CLI exchanged synthetic sessions in a private test directory. The additive tables retained database version 2. Old live calibration references require recalibration.
- Core, feasibility and network tests passed AddressSanitizer and UndefinedBehaviorSanitizer. No claims about ThreadSanitizer, GUI memory safety, LLDB, Apple Instruments, long-duration operation or production deployment.
- The development terminal archive passed checksum verification, extraction, installation, repair, verification and removal tests with Zsh, Bash and Fish in temporary homes.
- The local feature branch is saved separately because the workspace sandbox blocks writes to the primary .git directory. No branch was pushed or tagged as a stable release.

## Next decision

Validate on a real authorized Wi-Fi link in a normal Terminal. Run `./build/cmst doctor --feasibility`, then `./build/cmst traffic --count 10` only after reviewing its consent prompt. Cross-check with operating-system measurements. Before integrating a router, identify the exact model, firmware and documented read-only scopes. Do not provide passwords or tokens in chat.
