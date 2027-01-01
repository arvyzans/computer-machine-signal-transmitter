#!/bin/sh
set -eu
export CMST_HOME="$(mktemp -d)"
trap 'rm -rf "$CMST_HOME"' EXIT
cmst="$1"
test "$("$cmst" version)" = "CMST 0.1.0-alpha.1"
"$cmst" help | grep -Fx "Developed by arvyzans"
"$cmst" status | grep Restricted
if "$cmst" doctor; then exit 1; fi
"$cmst" config interval_ms 100
"$cmst" monitor --simulation --count 1
if "$cmst" export 1 "$CMST_HOME/off.csv"; then exit 1; fi
"$cmst" config record_samples true
"$cmst" monitor --simulation --count 3
"$cmst" export 2 "$CMST_HOME/data.csv"
"$cmst" inspect "$CMST_HOME/data.csv" | grep simulation
"$cmst" import "$CMST_HOME/data.csv"
"$cmst" export 3 "$CMST_HOME/data.json"
"$cmst" replay "$CMST_HOME/data.json" | grep 'replay / simulation'
"$cmst" authorize grant
"$cmst" status | grep Authorized
"$cmst" authorize revoke
if "$cmst" monitor --count 1; then exit 1; fi

"$cmst" config distance_mm 2350
"$cmst" config | grep 'distance_mm = 2350'
if "$cmst" config distance_mm -1; then exit 1; fi
"$cmst" config distance_mm 0
"$cmst" config | grep 'distance_mm = 0'

printf '  [monitoring]  # settings\r\ninterval_ms = 200\r\n' > "$CMST_HOME/config.toml"
"$cmst" config | grep 'interval_ms = 200'
"$cmst" config threshold 5 >/dev/null &
first=$!
"$cmst" config window_seconds 42 >/dev/null &
second=$!
wait "$first"
wait "$second"
"$cmst" config | grep 'threshold = 5'
"$cmst" config | grep 'window_seconds = 42'

target="$CMST_HOME/race.csv"
"$cmst" export 2 "$target" &
first=$!
"$cmst" export 2 "$target" &
second=$!
wins=0
if wait "$first"; then wins=$((wins+1)); fi
if wait "$second"; then wins=$((wins+1)); fi
test "$wins" = 1
cmp "$target" "$CMST_HOME/data.csv"
