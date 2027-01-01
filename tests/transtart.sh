#!/bin/zsh
set -eu
root=${0:A:h:h}
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
export HOME="$temp/home directory" ZDOTDIR="$temp/home directory"
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
mkdir -p "$HOME" "$temp/App folder/build"
cp "$root/install-transtart.command" "$temp/App folder/"
cp "$1" "$temp/App folder/build/cmst"
cd /
source "$temp/App folder/install-transtart.command"
transtart version
source "$temp/App folder/install-transtart.command"
[[ $(grep -c 'CMST transtart' "$HOME/.zshenv") == 1 ]]
mv "$temp/App folder" "$temp/moved"
PATH=/usr/bin:/bin /bin/zsh -c 'cd /tmp && transtart version'
PATH=/usr/bin:/bin /bin/zsh -lic 'cd / && transtart help' | grep 'CM Signal Transmitter'
/bin/bash -c 'cd / && transtart version'
