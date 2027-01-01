#!/bin/sh
set -eu
export CMST_HOME="$(mktemp -d)"
trap 'rm -rf "$CMST_HOME"' EXIT
cmst="$1"
"$cmst" config interval_ms 100
"$cmst" monitor --simulation --count 30 >/dev/null 2>"$CMST_HOME/quiet"
test ! -s "$CMST_HOME/quiet"
"$cmst" calibrate --simulation >/dev/null
"$cmst" monitor --simulation --count 43 >"$CMST_HOME/readings" 2>"$CMST_HOME/warnings"
test "$(grep -c 'WARNING.*simulation.*Signal anomaly' "$CMST_HOME/warnings")" = 1
if grep -i 'motion' "$CMST_HOME/readings"; then exit 1; fi
grep 'Signal anomaly' "$CMST_HOME/readings"
test "$("$cmst" history | grep -c 'Signal anomaly')" = 1
"$cmst" help | grep -iw gui

grep 'duration ' "$CMST_HOME/readings"
"$cmst" history | grep -E 'duration [0-9]+[.][0-9]{3} s'
"$cmst" monitor --simulation --count 29 >/dev/null
"$cmst" history | grep 'observed >='
