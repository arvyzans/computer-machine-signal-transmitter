#!/bin/sh
# Opt-in only. No grants, raw recording or persistent test reports.
set -eu
[ "$#" = 1 ] || { echo 'Usage: tests/hardware-soak.sh ./build/cmst' >&2; exit 2; }
printf '%s\n' 'Run read-only Wi-Fi diagnostics repeatedly for one hour on this authorized Mac?' 'An existing Wi-Fi grant is required. Ctrl-C stops the test. Type allow to continue.'
read -r consent
[ "$consent" = allow ] || exit 1
exec python3 -I - "$1" <<'PY'
import subprocess
import sys
import time

start = time.monotonic()
count = 0
try:
    while time.monotonic() - start < 3600:
        # Use the same read-only diagnostic as the UI. Recheck consent on every poll.
        result = subprocess.run([sys.argv[1], "doctor", "--feasibility"],
                                capture_output=True, timeout=30)
        if result.returncode or b"PASS Native RSSI" not in result.stdout:
            sys.exit("Stopped. Check Wi-Fi, permission and availability using cmst doctor --feasibility.")
        count += 1
        print(f"{count} diagnostic windows completed in {time.monotonic()-start:.0f} seconds", flush=True)
        time.sleep(min(10, max(0, 3600-(time.monotonic()-start))))
except (KeyboardInterrupt, subprocess.TimeoutExpired):
    sys.exit("Hardware test interrupted or timed out.")
PY
