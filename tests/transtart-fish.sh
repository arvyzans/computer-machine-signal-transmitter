#!/bin/sh
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
export HOME="$temp/test user" XDG_CONFIG_HOME="$temp/config" XDG_DATA_HOME="$temp/data" XDG_CACHE_HOME="$temp/cache"
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
mkdir -p "$HOME" "$temp/App folder/build"
cp "$root"/install-transtart.* "$temp/App folder/"
cp "$1" "$temp/App folder/build/cmst"
cd /
"$2" -c 'source "$argv[1]"; and transtart version; and source "$argv[1]"; and transtart help' "$temp/App folder/install-transtart.fish"
test ! -e "$HOME/.zshenv"
mv "$temp/App folder" "$temp/relocated"
"$2" -c 'cd /tmp; and transtart version; and test (type -p transtart) = "$HOME/.local/bin/transtart"'
