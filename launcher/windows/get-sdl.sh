#!/bin/sh
# Downloads the SDL2, SDL2_ttf and SDL2_image development files for MinGW
# (64-bit) into one folder, for "make ember.exe WIN_SDL=<that folder>".
#   launcher/windows/get-sdl.sh [folder]      (default: launcher/windows/sdl)
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu
out=${1:-$(dirname "$0")/sdl}
SDL=2.30.10 TTF=2.22.0 IMG=2.8.2
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for x in "SDL SDL2 $SDL" "SDL_ttf SDL2_ttf $TTF" "SDL_image SDL2_image $IMG"; do
    set -- $x
    curl -fsSL -o "$tmp/$2.tar.gz" "https://github.com/libsdl-org/$1/releases/download/release-$3/$2-devel-$3-mingw.tar.gz"
    tar -xzf "$tmp/$2.tar.gz" -C "$tmp"
    mkdir -p "$out"
    cp -r "$tmp/$2-$3/x86_64-w64-mingw32/." "$out/"
done
echo "SDL for MinGW in $out"
