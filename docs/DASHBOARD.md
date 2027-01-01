# Scientific dashboard

## Local developer build

The optional GUI uses Qt 6 Widgets, Gui, Core and SVG. The verified local build resolves shared frameworks and platform plugins from existing Qt build trees. Keep those trees in place. The app is not self-contained. On this workspace, launch with `./build/cmst gui` or open `build/CMST.app`. The standalone terminal ZIP does not include the Qt runtime or the GUI.

To reproduce the developer configuration with existing approved sources, set FTXUI_SOURCE to the checkout listed in DEPENDENCIES.md. For the existing source tree the following uses its two local Qt builds.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMST_GUI=ON \
  -DFTXUI_SOURCE="$FTXUI_SOURCE" \
  -DCMAKE_PREFIX_PATH="$PWD/build-qtbase;$PWD/build-qtsvg" \
  -DQt6Svg_DIR="$PWD/build-qtsvg/lib/cmake/Qt6Svg"
cmake --build build -j4
ctest --test-dir build --output-on-failure
./build/cmst gui
```

## Start without Wi-Fi

1. Keep Simulation selected. Choose **Calibrate selected source** and wait for 20 readings.
2. Press **Start** to run the synthetic source. The dashboard displays a source label and separate system, signal, disturbance, link and plot sections. Drag splitters to resize.
3. Choose Waveform, Normalized, Variance, Spectrum or Neural topology. The waveform shows raw RSSI in cyan and EMA in violet. A dashed line marks the reference. An amber onset indicates a threshold crossing of unknown cause.
4. Scroll or use + and − to zoom. Click a data position or drag the time slider to inspect. **Freeze view** holds the display while acquisition and any enabled recording continue. **Stop** ends acquisition. The most recent 3,600 readings are retained in the display. The oldest frozen reading may roll out.
5. **Monitoring → Inspect buffered anomalies** lists local event observations. **Monitoring → Topology Replay** starts manual inspection at the oldest buffered observation. Drag to pan and select nodes to inspect them. Graph coordinates have no physical meaning.

The spectrum displays a mean-removed projection of the most recent 8–256 usable values against elapsed monotonic time. It requires one measurement key and rejects missing samples or jitter greater than 10% of the mean interval. Frequencies are in Hz of RSSI variation. The scale is a one-sided amplitude in dB, without doubling the Nyquist component. No carrier, CSI or physical localization is measured.

## Authorized work

**Authorize Wi-Fi** records application consent. **System Doctor** checks the available interface and database. Live mode requires a new clear-path calibration after changing the polling interval or manual placement value. Live and synthetic references are separate. A network switch using identical channel, interface and band may be undetectable. Recalibrate after environmental changes.

**Network operator** reads the Mac interface and OS-reported gateway. It does not enumerate peers. **Traffic analytics** requires separate consent to sample local byte counters for up to an hour. The second prompt controls optional SQLite persistence. The traffic plot shows local Mac download and upload, including local traffic. Totals sum only valid measurement intervals. Gaps, counter decreases and index changes invalidate an interval. Unavailable interfaces stop the task. Counters cannot identify internet usage or attribute activity to another device.

Use **Traffic → Last saved timeline** to view the most recent recorded series. The database retains valid intervals with UTC and elapsed timestamps. Traffic CSV and JSON exports include valid intervals within the visible time window, ending at the selected cursor. The file manager currently opens RSSI and topology data. External traffic files are export-only.

## Files

Open a CSV or JSON signal recording for read-only inspection, compare two datasets by whole-file mean and population SD, or replay with recorded timing. CSV previews stream through validation. Database previews page through 512 samples at a time. JSON parsing, explicit imports and timed file replay still materialize bounded datasets. CSV input is limited to 64 MiB and JSON to 8 MiB. Both are limited to 500,000 readings. Recorded history has no inferred route, live calibration or fabricated client list.

Choose **File → Import to database** to persist a validated recording. Select session IDs from Session history. Delete individual sessions, profiles or traffic history through the corresponding menus. Exporting a signal dataset writes raw readings in the visible time window. PNG and SVG show the plot. Review addresses and local details before exporting. Exports use a private temporary file in the destination directory followed by exclusive atomic publication. Existing files are preserved. A forced shutdown may leave a hidden temporary file.

## Topology files

**File → Open topology history** accepts local UTF-8 JSON in the following format. The example is entirely synthetic.

```json
{
  "schema": "cmst.topology.v1",
  "snapshots": [{
    "utc": "2027-01-01T00:00:00.000Z",
    "source": "simulation",
    "devices": [
      {"id":"demo-mac","kind":"mac"},
      {"id":"demo-peer","kind":"computer"}
    ],
    "links": [{"from":"demo-mac","to":"demo-peer","evidence":"simulated"}]
  }]
}
```

Allowed categories are router, access-point, mac, phone, computer, iot, client, gateway and unknown. Optional device fields are hostname, ipv4 and ipv6. IDs, source names and hostnames accept 1–64 ASCII letters, digits, periods, underscores or hyphens. An edge must reference two distinct nodes in its own snapshot and use reported, inferred, unknown or simulated evidence. Imported assertions are unverified. Missing observations say nothing about disconnection.

Timestamps must increase strictly in UTC with milliseconds. Maximum file size is 4 MiB, with 3,600 snapshots, 25,000 total observations, 128 nodes and 256 links per snapshot. Filter or select nodes and links, scroll to zoom and drag to pan. The viewer steps through one snapshot per second irrespective of the observation intervals. JSON exports all validated snapshots, including filtered nodes. PNG and SVG export the current view.
