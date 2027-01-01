#!/bin/sh
# Create a private build input from committed source, excluding repository history.
set -eu
[ "$#" = 2 ] || { echo "Usage: tools/stage-source.sh FTXUI_CHECKOUT NEW_DIRECTORY" >&2; exit 2; }
root=$(CDPATH= cd "$(dirname "$0")/.." && pwd -P)
gitcmd="$root/tools/cmst-git"
ftxui=$1
stage=$2
pin=cdf28903a7781f97ba94d30b79c3a4b0c97ccce7
changes=$("$gitcmd" status --porcelain)
[ -z "$changes" ] || { echo "Commit reviewed changes first." >&2; exit 1; }
[ "$(git -C "$ftxui" rev-parse HEAD)" = "$pin" ] || { echo "Unexpected FTXUI version." >&2; exit 1; }
umask 077
mkdir "$stage"
mkdir "$stage/CMST" "$stage/FTXUI"
"$gitcmd" archive --format=tar HEAD > "$stage/project.tar"
git -C "$ftxui" archive --format=tar "$pin" > "$stage/library.tar"
tar -xf "$stage/project.tar" -C "$stage/CMST"
tar -xf "$stage/library.tar" -C "$stage/FTXUI"
rm "$stage/project.tar" "$stage/library.tar"
cmake -DFTXUI_SOURCE="$(cd "$stage/FTXUI" && pwd -P)" -P "$stage/CMST/cmake/VerifyFTXUI.cmake"
cat > "$stage/BUILD.txt" <<'TEXT'
Use macOS ARM64, Apple Command Line Tools and CMake 3.24 or newer.
Run from this directory with a UTF-8 shell.

cmake -S CMST -B build -DCMAKE_BUILD_TYPE=Release -DFTXUI_SOURCE="$PWD/FTXUI"
cmake --build build -j4
ctest --test-dir build --output-on-failure

The terminal program is build/cmst. See CMST/COPYRIGHT, CMST/LICENSE,
CMST/THIRD_PARTY_NOTICES.txt and FTXUI/LICENSE for terms and notices.
TEXT
