# CM Signal Transmitter v0.1.0-alpha.1

Developed by [arvyzans](https://github.com/arvyzans)

**Experimental macOS ARM64 source preview.** Start with simulation. This release provides source, build instructions and tests. It includes no precompiled executable, signed app, dependency checkout or installation package.

## Release scope

**CMST v0.1.0-alpha.1 is ready for public release as a source-only alpha.** Publish the clean, single-commit snapshot. Keep the development repository private because earlier commits contain retired artwork. Compiled installers and app bundles still require separate review.

## Try it

Follow [Build and test](README.md#build-and-test) with Apple Command Line Tools, CMake, Git and the pinned FTXUI source. Python 3 enables additional tests. From a terminal build, run the following commands to try a synthetic signal without granting Wi-Fi access.

```sh
./build/cmst version
./build/cmst monitor --simulation --count 10
```

The terminal and optional Qt dashboard share signal filtering, calibration, local history and read-only monitoring logic. The dashboard source targets an experimental development build. The terminal is the supported starting point for this preview.

## Known limitations

- Live RSSI availability and polling vary with hardware, association and permissions. An hour-long live stability test and field validation remain outstanding. Polling frequency does not establish hardware refresh frequency.
- A signal change has many possible causes. CMST cannot identify people, locate obstacles or establish intrusion. Do not use this preview for safety decisions or as a security alarm.
- CSI, router client lists, per-device bandwidth and WAN accounting are unavailable. Local interface counters can include non-internet traffic. Topology is limited to available logical evidence.
- Monitoring requires permission. The application grant does not override macOS restrictions. Only use networks and datasets you are authorized to observe.
- Session summaries, logs, imports and backups can contain sensitive information. They are unencrypted. Stopping sample recording does not delete existing data. Keep reports private and use synthetic examples for issues.
- No independent security certification, signing or notarization is claimed. Review [security notes](SECURITY.md) and [engineering status](docs/PHASES.md).

## Distribution scope

The original project and Pip artwork are licensed under [GPL version 3 only](LICENSE), without warranty. This snapshot contains the source and notices listed in the [source review](DEPENDENCIES.md#source-alpha-review). Distribution checks for compiled products remain open. No older development archive is part of this release.
