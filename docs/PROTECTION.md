# Shared protection and verification

The GUI and terminal use the same engine. New acquisition paths must enforce consent at their native boundary and validate results before returning them. Do not expose raw acquisition wrappers to interface code. The license checks run at configure and package time, without starting a background service.

| Component | Enforcement and failure behavior |
|---|---|
| AHCE | Radio construction requires authorization. CoreWLAN readings require a powered interface, channel and usable RSSI. Missing measurements block live sensing. CSI has no provider. Interface counters can work independently of signal measurements. |
| ASVE | Reject nonfinite, zero or out-of-range RSSI and non-increasing sample times. Clear filter state on missing values, source changes or gaps over 30 seconds. Require a complete 20-reading calibration, matching variance, timing and count, SD at most 3 dB, and age below one day. Live startup checks the clear link. Replay retains the recorded origin and runs without a baseline. |
| NDVE | Validate endpoint syntax and scope, discard unusable addresses and show logical routes only. Local counter reads require a separate consent decision. Compute bit rates from elapsed time and matching interface counters. Skip discontinuities and reject overflowing totals or inconsistent stored series. |
| CSIE | Only unprivileged Wi-Fi access and consented local counters are enabled. Deny other capabilities by default. Recheck the grant before returning native samples. A failed grant audit rolls back the grant. Revocation takes effect before audit insertion. No credentials are requested or stored. |
| FIRE | Stop failed tasks and require an explicit restart. Bound queued GUI measurements to 128, the filter to 20 readings and SQL result payloads to 16 MiB per query. Ctrl-C requests cooperative cancellation. Commit related sample and event changes together. Preserve the previous daily snapshot if verification fails. |
| LCE | Require the reviewed FTXUI revision and notice at configure time. Collect declared Qt source candidates separately from the runtime snapshot. Block ZIP packaging during unresolved review. See [dependency evidence](../DEPENDENCIES.md). |

The alarm statistic measures EMA deviation from the reference mean in units of the larger of 1 dB and baseline SD. The threshold is configurable. It is a heuristic. A crossing may occur on one reading. There is no validated false-positive rate, classification of people or physical localization. Poll timing cannot establish the radio's actual refresh rate. Recalibrate after changes in placement, access point or surroundings that the software cannot observe.

CSV reads use bounded lines and a regular file descriptor. JSON is decoded in memory with an 8 MiB input cap. Topology previews have a separate 4 MiB limit. Input claims about origin are untrusted. Backups use a private staging directory, a cooperative 120-second deadline, a read-only reopen and both [SQLite integrity and foreign-key checks](https://www.sqlite.org/pragma.html#pragma_integrity_check) before replacement. Run backup.py through an authorized scheduler for daily operation. No schedule was installed by this change.

## Verification on the local ARM64 development build

- Built the CLI and optional Qt dashboard. All 16 CTest cases passed, including the expected release refusal, offscreen dashboard, installer, revocation, malformed input, backup preservation and rollback tests.
- Ran core, network, feasibility and protection tests under AddressSanitizer and UndefinedBehaviorSanitizer without reported failures. Interrupted a synthetic CLI monitor with SIGINT and reopened the store successfully.
- A release-build loop processed 100,000 synthetic readings in about 0.045 seconds in one run. It checked filter size and absence of alerts for that input. This excludes I/O, radio acquisition, rendering and long-duration memory behavior.

## Remaining risks

No live Wi-Fi or router access was exercised in these tests. Hardware cadence, permission changes during OS calls, interface reassociation, WAN and per-device accounting remain unverified. No active discovery, packet inspection, credential service, communication service or honeypot was added. Any future credential feature requires separate consent and Keychain integration.

Failure containment is in-process. Crashes, blocked native calls, memory exhaustion, same-user database tampering and concurrent file changes remain risks. The caps do not guarantee a process-wide memory or CPU ceiling. SQLite and backups are private but unencrypted. Session summaries and event metadata can persist with raw recording off. Deletion, backup restore drills, concurrent revocation, ACLs, thread sanitization, long-duration performance and scientific field validation need further work. No comprehensive vulnerability or transitive license clearance, signing or notarization was performed.
