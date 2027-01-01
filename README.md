# CM Signal Transmitter

Developed by [arvyzans](https://github.com/arvyzans)

Computer Machine Open Source · **v0.1.0-alpha.1** · macOS ARM64 · GPL-3.0-only

**Ready for public release as a source-only alpha.** See [release scope](RELEASE.md#release-scope) for what to publish.

> **Experimental software.** Start with simulation. Wi-Fi signal changes cannot identify people or establish that an intrusion occurred. Do not rely on CMST for alarms or safety decisions. Local records and backups are unencrypted. Use only networks you are authorized to monitor.

[Build and test](#build-and-test) · [Alpha notes and limitations](RELEASE.md) · [Report a security issue](SECURITY.md)

CMST is a local Wi-Fi signal monitor with an independent terminal client and optional Qt scientific dashboard. It uses CoreWLAN and Network.framework after authorization, with FTXUI for the dashboard and SQLite for local history. It requires no cloud service or administrator access.

See [CONTRIBUTING.md](CONTRIBUTING.md) for local checks, bug reports and pull requests.

## Desktop preview

Run `./build/cmst gui` from a GUI-enabled build. The app starts idle with Simulation selected. See the [dashboard guide](docs/DASHBOARD.md), [phase status](docs/PHASES.md) and [security assessment](SECURITY.md). This development build depends on local Qt frameworks. This alpha includes source only. Build the terminal first. No executable, framework, installer ZIP or signed app is supplied.

## License

Copyright (C) 2027 Computer Machine Open Source and CMST contributors. CMST and Pip, its ASCII fish mascot, are free software under the [GNU General Public License version 3 only](LICENSE) (`GPL-3.0-only`), without warranty. See [COPYRIGHT](COPYRIGHT), [third-party notices](THIRD_PARTY_NOTICES.txt) and the [dependency review](DEPENDENCIES.md).

## Install into the current directory

The installer displays Pip the ASCII fish in [wide](installer/wide.txt), [standard](installer/radio.txt) or [compact](installer/compact.txt) form depending on terminal size. If you already have a launcher, rerun `./cmst-installer --setup` to refresh the embedded artwork.

Once per account, double-click **Enable cmst-installer.command** or run `./cmst-installer --setup` from a built project or an extracted terminal ZIP. This creates a self-contained launcher in `~/.local/bin`. It configures the current login shell if needed. Open a new terminal, then choose any writable directory.

```sh
cd ~/Downloads
cmst-installer
```

Press Enter on **Install CMST**. Choose **Launch CMST** or press Q and run `./cmst`. In this example the executable is `~/Downloads/cmst`. The installer leaves a private `.cmst-install` receipt in the same directory. Keep it for verification, updates, and removal. Run `cmst-installer` in that directory again for maintenance. An unrelated or modified executable is left untouched.

Separate directories can hold independent terminal binaries. They share the account's normal CMST settings and history unless you set CMST_HOME. The command does not install Qt, change transtart, or add the destination directory to PATH. Rerun setup from a new build to refresh the launcher, then update each desired copy.

## Interactive installer

Open **Install CMST.command** in the extracted package or run `./Install\ CMST.command` from this folder after building `build/cmst`. Use arrows or 1–5 and Enter to install, verify, repair, launch or uninstall. Press Q to quit. Use at least 100×34 for the largest fish, 80×30 for the standard drawing or 66×24 for compact mode. See [installer notes](installer/README.txt) for shell changes and removal details.

Binary packaging is blocked pending distribution review. Existing ZIP files and previously configured launchers may contain older builds. For local testing, run the current build directly or repeat setup from the rebuilt project. See [protection and verification](docs/PROTECTION.md).

## Start from any directory

The examples below assume a built checkout at `~/Downloads/CMST`. Adjust the path to match your checkout. Use the installer for your shell. Check your login shell with `echo $SHELL`. Both installers copy the app to `~/.local/bin/transtart` without administrator privileges.

**Fish** (including Homebrew Fish at `/opt/homebrew/bin/fish`)

```fish
source ~/Downloads/CMST/install-transtart.fish; and transtart
```

This activates the command immediately and saves the directory for future Fish sessions using `fish_add_path`. The .command file uses zsh syntax and cannot be sourced in Fish. Verify the installation with `type -a transtart` and `transtart version`. If you just want to launch the dashboard without installing, run `~/Downloads/CMST/build/cmst`.

**Zsh**

```zsh
source ~/Downloads/CMST/install-transtart.command
transtart
```

The installer copies the executable to `~/.local/bin/transtart` and adds that directory to the search path in `~/.zshenv` (or the configured ZDOTDIR). Sourcing activates it immediately. Double-clicking the installer in Finder works for newly opened zsh windows. Existing windows may need to be reopened. An old CMST alias pointing to the same build is retired. No administrator privileges are required.

Use `transtart`, `transtart status` or `transtart help` from any directory. The installed copy remains available if the source folder moves. Rerun the installer after rebuilding to update that copy. Other shells must include `$HOME/.local/bin` in PATH. The interactive dashboard requires a terminal, and live monitoring still requires authorization and calibration.

## Terminal dashboard

For the full panel layout, use at least 100 columns by 29 rows. A taller window shows recent sessions below the command list. The overview lists session counts by source. Monitoring shows the numeric score and threshold. The newest reading is highlighted. Smaller windows collapse the panels automatically.

Type a command number from **1** to **14** or use **← / →** or **↑ / ↓** to highlight a command. Press **Enter** to open it. Left and right wrap between the first and last commands.

During monitoring, use **1** for signal, **2** for link, **3** for radio, **4** for statistics, **5** for events and **6** for readings. **← / →** cycle through these panels. Press **0** to return to all panels. Switching views leaves monitoring and alerts active.

Press **m** for live monitoring, **h** for event history or **c** for configuration. In history, sessions and logs, use the arrow keys to inspect a record and **Q** to return. These lists show the latest 100 records.

Run `transtart` anywhere after installation or `./build/cmst` from the CMST folder. Use the arrow keys and Return. Select **authorize** and type **grant**, run **doctor**, then **calibrate** while the room is still and the space between the router and Mac is clear. Type **ready** and wait for 20 readings. Choose **monitor** to start. Only one live session can use the same data directory at a time.

### Wi-Fi IP addresses and distance

Press **2** during authorized live monitoring, or use `transtart doctor`. **Mac IP** is the local address on the Wi-Fi interface. **GW IP** is a gateway address reported for the Wi-Fi path. The gateway may be a different device from the wireless access point. CMST prefers IPv4 and falls back to IPv6 when available. Unknown addresses show N/A. CMST excludes these addresses from its database, logs and exports. Simulation does not look up network addresses.

**Manual** shows the distance you measured between the Mac and access point. RSSI cannot determine this distance with millimeter accuracy. Use **config** and enter `distance_mm`, or run the following example for a measured 2.35 m. Replace 2350 with your own measurement.

```sh
transtart config distance_mm 2350
```

The value applies to future live sessions until changed. Update it after moving either device or switching networks. Set it to 0 to clear it. Changing it requires a new live calibration. It never contributes to the anomaly score.

### Read-only feasibility checks

Run `./build/cmst doctor --feasibility` with an existing Wi-Fi grant. This diagnostic opens the current schema read-only and does not persist observations. It requests 21 native RSSI polls separated by 250 ms sleeps. Poll throughput and value transitions cannot establish the hardware refresh frequency. A missing interface, missing channel or invalid RSSI stops the check.

Run `./build/cmst traffic` and explicitly type `allow` for one pair of 64-bit local Wi-Fi counter reads about one second apart. This only measures the Mac interface. No packet capture, router query, client identification or WAN estimate takes place. A subsequent run requires new consent. See [feasibility results](docs/FEASIBILITY.md).

The terminal provides numeric readings only. The legacy window_seconds setting is retained for configuration compatibility. Graphical displays are exclusive to the Qt dashboard. Use `./build/cmst devices` or `./build/cmst topology` for an authorized read-only Mac and logical route summary. Use `./build/cmst traffic --count 10` for ten local rate intervals.

### Before live monitoring starts

Calibrate again after upgrading. Older profiles did not require you to confirm a clear environment. CMST uses your reference to check signal quality. RSSI cannot establish whether the physical path is unobstructed. A static obstruction during calibration, multipath, interference or a router change can mislead the check.

Live monitoring waits for six consecutive qualifying samples one second apart. CMST checks for an available Wi-Fi path, a configured gateway, valid channel and interface, RSSI of at least −75 dBm and, where noise is reported, SNR of at least 15 dB. Each reading must be within 4 dB of the reference mean and below the configured anomaly threshold in baseline units. The six readings must span at most 6 dB. These are experimental defaults.

An out-of-range reading resets the count. The check times out after 30 seconds without opening a recording session. If the link changes or measurements disappear, check Wi-Fi and recalibrate before retrying. Once started, unusual RSSI values feed the alert system. Simulation and replay do not use the live startup check.

When the calibrated signal crosses the configured threshold, a red warning stays on screen until acknowledged or replaced by a newer event. It shows the source, event number, UTC onset, RSSI and score. Each new event sends one terminal bell. Whether you hear a sound depends on terminal settings. The cause of a sustained anomaly is unknown. It cannot establish that someone is present.

- **A** acknowledges the banner. Monitoring and history continue.
- **Q** stops the monitor and returns to the dashboard. **Q** again exits CMST.
- **history** lists recent recorded events, including simulation events with their source.
- **calibrate simulation**, then **simulation**, tests the warning without Wi-Fi access. At default settings the first synthetic change starts roughly 6 seconds into monitoring.

Alerts require an active monitoring session and valid calibration. Restricted mode permits simulation and replay. Replay and uncalibrated readings never trigger anomaly alerts. A detected link interruption or channel change stops monitoring and requires recalibration. Revoke authorization using **authorize** and **revoke**.

### Disturbance duration

During monitoring, press **5** to see the event timer. **Ongoing** measures time since the first reading at or above the anomaly threshold. **Duration** retains the last result after the first below-threshold reading. Acknowledging the warning does not stop timing. Press **h** on the dashboard or run `transtart history` to see saved durations and end times.

Times use the monotonic sampling clock. The display shows milliseconds, but accuracy is limited by polling, radio updates and smoothing. A value prefixed by `>=` is a lower bound because recovery was not observed. Older events show N/A. The timer describes signal changes. A single RSSI link cannot determine an object's physical length or distance.

SQLite v1 databases upgrade automatically on first use. Update any previously installed `transtart` copy before opening the upgraded database.

## Direct terminal commands

```sh
./build/cmst authorize grant
./build/cmst doctor
./build/cmst calibrate
./build/cmst monitor
./build/cmst history
./build/cmst authorize revoke
```

In direct command mode, readings go to standard output and event warnings go to standard error. Press Ctrl+C to stop. Redirected warnings contain plain text. Run `./build/cmst help` for more commands.

## Build and test

Use recent Xcode Command Line Tools, CMake and FTXUI. The default terminal build has no Qt or Ninja requirement. Use the FTXUI revision in [DEPENDENCIES.md](DEPENDENCIES.md).

```sh
git clone --depth 1 --branch v5.0.0 https://github.com/ArthurSonzogni/FTXUI.git build-deps/ftxui
cmake -S . -B build -DFTXUI_SOURCE="$PWD/build-deps/ftxui" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 4
ctest --test-dir build --output-on-failure
./build/cmst version
./build/cmst monitor --simulation --count 10
```

## Data and settings

The default directory is `~/Library/Application Support/CMST`. Set `CMST_HOME` to isolate test data. SQLite schema v2 with additive traffic and calibration detail tables stores consent, diagnostics, calibration, session summaries, events, imports and optionally samples with EMA and variance. No raw sample recording by default. Calibration profiles and event summaries are still saved. Explicit imports persist the dataset. Database files are local and unencrypted. Normal database opens apply retention by record creation time. Authorization controls skip retention so invalid settings cannot block revocation. Deleting expired rows makes database space reusable.

```sh
./build/cmst config
./build/cmst config record_samples true
./build/cmst monitor --simulation --count 15
./build/cmst sessions
# Replace 1 with the printed session ID. Choose new output paths.
./build/cmst export 1 sample.csv
./build/cmst inspect sample.csv
./build/cmst import sample.csv
./build/cmst replay sample.csv
./build/cmst export 1 sample.json
./build/cmst config record_samples false
```

The first configuration change writes config.toml. The parser supports this small TOML subset with one [monitoring] section, unquoted numeric and boolean scalars, and # comments. The CLI rewrites the section when saving.

| Setting | Default | Accepted |
|---|---:|---|
| interval_ms | 250 | 100–10000 |
| threshold | 3 | 1–100 |
| window_seconds | 15 | 1–3600 |
| record_samples | false | true or false |
| retention_days | 30 | 1–3650 |
| distance_mm | 0 | Whole millimeters, 0 clears the manual distance |

CSV uses unquoted UTF-8 scalar fields. The five required columns are timestamp_utc,elapsed_ms,source,rssi_dbm,valid. Exports append data_origin,interface,channel,band. A five-column file has unknown origin. Timestamps use YYYY-MM-DDTHH:MM:SS.sssZ. UTC must never move backward. Elapsed milliseconds increase strictly, source is RSSI, and a missing reading has a blank rssi_dbm and valid=false. Channel 0 means unavailable. JSON v1 includes schema_version, measurement_source, measurement_unit, data_origin, csi_supported and samples. Missing RSSI is null. Replay always displays its recorded origin separately. Imported provenance is self-reported.

CSV inputs are limited to 64 MiB and JSON inputs to 8 MiB. Both allow up to 500,000 rows. Recorded sessions stop at 500,000 samples. Use CSV for exports above 50,000 rows or 8 MiB of JSON.

## Measurement limits

- Poll timestamps reflect software reads. Hardware refresh rate can differ. Wi-Fi path and gateway configuration do not confirm gateway reachability. Latency and packet loss are unavailable.
- The filter computes a 20-reading population variance, mean, median, standard deviation, z-score, peak and outlier flags, and an exponential moving average with weight 0.25. Missing samples reset filtering. 
- A 20-reading calibration passes with population SD at most 3 dB. Profiles expire after 24 hours and are keyed by origin, interface, channel and band. Live keys also include the polling interval and manual placement setting. Recalibrate after moving the device or changing routers, even on the same channel. CMST cannot detect every environment change.
- Score = absolute difference between EMA and baseline mean divided by max(1 dB, baseline SD). A threshold crossing records a signal anomaly. The cause remains unknown. Interference and unrelated changes can produce the same response. No identity, position, activity or confidence estimate is inferred.
- No verified CSI provider, router API integration, ZIP session archives or high-volume scientific formats are included. Stored recordings can be replayed without applying a live calibration.

## Local security and backups

Use separate macOS accounts for separate users. Anyone running software under your account can access your data. CMST has no web login or network service. The grant prompt controls Wi-Fi collection. Use a private directory owned by your account (mode 0700) for CMST_HOME. Release builds are the default. Keep the system SQLite library current through macOS updates.

Run `python3 -I backup.py` to snapshot the default account database into the private `~/Library/Application Support/CMST/backups/` directory. Each successful run replaces today's snapshot and removes dated snapshots seven days old or older. The script checks schema version, required tables and columns, database integrity and foreign keys before replacement. A database with no application rows cannot replace an existing daily snapshot. It excludes config.toml and custom CMST_HOME directories. Scheduling is separate from installation.

Snapshots include consent, calibration and history. They are unencrypted and may retain deleted records until rotated. Never distribute the workspace or its hidden directories. Keep a separate encrypted copy for disk failure recovery. To inspect a restore, copy a snapshot to a new private directory as cmst.sqlite3, point CMST_HOME at that directory and run `transtart sessions`. Normal retention rules apply on open. Check authorization before using restored data.


## Local validation

To exercise hardware stability, use only an authorized Mac with an existing CMST Wi-Fi grant. Run `tests/hardware-soak.sh ./build/cmst` and confirm at the prompt. The test repeats read-only diagnostic windows for an hour and stops on failure. It does not create grants or save raw measurements. This tests intermittent diagnostic availability, not continuous sampling or hardware refresh frequency.

Use `./tools/cmst-git status -sb` in a managed workspace with a read-only primary checkout. The wrapper selects the preserved development history outside the build directory when present. A normal clone uses Git directly.
