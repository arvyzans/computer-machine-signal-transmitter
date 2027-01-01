#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
# Local builds remain available while redistribution review is outstanding.
python3 -I tools/license_audit.py --release
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
name=CMST-macOS-arm64
folder="$tmp/$name"
mkdir -p "$folder/build" "$folder/installer" "$folder/licenses"
cp "${1:-build/cmst}" "$folder/build/cmst"
cp cmst-installer "Enable cmst-installer.command" "Install CMST.command" install-transtart.command install-transtart.fish "$folder/"
cp installer/radio.txt installer/compact.txt "$folder/installer/"
cp licenses/FTXUI.txt licenses/AHEasing.txt "$folder/licenses/"
cp LICENSE COPYRIGHT THIRD_PARTY_NOTICES.txt DEPENDENCIES.md "$folder/"
cp installer/README.txt "$folder/README.txt"
lipo -verify_arch arm64 "$folder/build/cmst"
if otool -L "$folder/build/cmst" | grep -q 'Qt.*framework'; then
  echo "This package only supports the standalone terminal build." >&2
  exit 1
fi
"$folder/build/cmst" version
ditto -c -k --norsrc --keepParent "$folder" "$tmp/$name.zip"
mkdir -p build/packages
mv "$tmp/$name.zip" "build/packages/$name.zip"
(cd build/packages && shasum -a 256 "$name.zip" > "$name.zip.sha256")
