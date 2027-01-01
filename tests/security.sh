#!/bin/sh
set -eu
root=$(mktemp -d)
trap 'rm -rf "$root"' EXIT
cmst=$1
export CMST_HOME="$root/one"
reject() {
    if "$cmst" "$@" >"$root/out" 2>&1; then exit 1; fi
    if grep -Eq 'PRIVATE_VALUE|sqlite3_|vector::|filesystem error' "$root/out"; then exit 1; fi
}
"$cmst" authorize grant
test "$(stat -f %Lp "$CMST_HOME")" = 700
test "$(stat -f %Lp "$CMST_HOME/cmst.sqlite3")" = 600
reject status extra
reject authorize revoke extra
reject monitor --simulation --count 0
reject monitor --simulation --count 1 --count 2
reject config threshold PRIVATE_VALUE
reject export 1.0 "$root/out.csv"
reject inspect "$root/PRIVATE_VALUE"
reject config interval_ms 99999999999999999999999999
"$cmst" status | grep Authorized
echo 'threshold = invalid' > "$CMST_HOME/config.toml"
"$cmst" authorize revoke | grep Restricted
reject authorize grant
echo 'threshold = 3' > "$CMST_HOME/config.toml"
"$cmst" status | grep Restricted
CMST_HOME="$root/two"
"$cmst" status | grep Restricted
chmod 755 "$CMST_HOME"
reject status
chmod 700 "$CMST_HOME"
ln -s "$root/one/config.toml" "$CMST_HOME/config.toml"
reject config
CMST_HOME="$root/three"
mkdir -m 700 "$CMST_HOME"
ln -s "$root/one/cmst.sqlite3" "$CMST_HOME/cmst.sqlite3"
reject status
CMST_HOME="$root/two"
unlink "$CMST_HOME/config.toml"
cp "$CMST_HOME/cmst.sqlite3" "$root/before"
reject doctor --feasibility
grep 'UNSUPPORTED CSI' "$root/out"
grep 'FAIL Wi-Fi authorization' "$root/out"
echo deny | reject traffic
grep 'Traffic access denied' "$root/out"
echo allow | reject traffic
grep 'FAIL Wi-Fi authorization' "$root/out"
cmp "$root/before" "$CMST_HOME/cmst.sqlite3"
reject devices
reject topology
reject traffic --count 0
reject traffic --count 86401
