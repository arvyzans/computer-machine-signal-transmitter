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
# Never pair an arbitrary prebuilt executable with a different source tree.
: "${FTXUI_SOURCE:?Set FTXUI_SOURCE to the pinned checkout}"
tools/stage-source.sh "$FTXUI_SOURCE" "$folder/source"
cmake -S "$folder/source/CMST" -B "$tmp/compile" -DCMAKE_BUILD_TYPE=Release -DFTXUI_SOURCE="$folder/source/FTXUI"
cmake --build "$tmp/compile" -j4
ctest --test-dir "$tmp/compile" --output-on-failure
cp "$tmp/compile/cmst" "$folder/build/cmst"
cd "$folder/source/CMST"
cp cmst-installer "Enable cmst-installer.command" "Install CMST.command" install-transtart.command install-transtart.fish "$folder/"
cp installer/wide.txt installer/radio.txt installer/compact.txt "$folder/installer/"
cp licenses/FTXUI.txt licenses/AHEasing.txt "$folder/licenses/"
cp LICENSE COPYRIGHT THIRD_PARTY_NOTICES.txt DEPENDENCIES.md "$folder/"
cp installer/README.txt "$folder/README.txt"
cd - >/dev/null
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
