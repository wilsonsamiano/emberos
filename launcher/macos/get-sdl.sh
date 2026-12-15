#!/bin/sh
# Downloads SDL2, SDL2_ttf and SDL2_image for macOS: SDL's own release disk
# images, whose frameworks hold both Apple (arm64) and Intel (x86_64) code,
# so one Ember.app runs on every Mac. Run on a Mac (it uses hdiutil).
#   launcher/macos/get-sdl.sh [folder]      (default: launcher/macos/sdl)
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu
out=${1:-$(dirname "$0")/sdl}
SDL=2.30.10 TTF=2.22.0 IMG=2.8.2
tmp=$(mktemp -d)
trap 'for m in "$tmp"/mnt-*; do [ -d "$m" ] && hdiutil detach -quiet "$m" || true; done; rm -rf "$tmp"' EXIT
mkdir -p "$out"
for x in "SDL SDL2 $SDL" "SDL_ttf SDL2_ttf $TTF" "SDL_image SDL2_image $IMG"; do
    set -- $x
    curl -fsSL -o "$tmp/$2.dmg" "https://github.com/libsdl-org/$1/releases/download/release-$3/$2-$3.dmg"
    hdiutil attach -quiet -nobrowse -readonly -mountpoint "$tmp/mnt-$2" "$tmp/$2.dmg"
    fw=$(find "$tmp/mnt-$2" -maxdepth 2 -type d -name "$2.framework" | head -n 1)
    [ -n "$fw" ] || { echo "no $2.framework in $2-$3.dmg" >&2; exit 1; }
    rm -rf "$out/$2.framework"
    # (ditto keeps the framework's links and its code signature)
    ditto "$fw" "$out/$2.framework"
    hdiutil detach -quiet "$tmp/mnt-$2"
done
lipo -archs "$out/SDL2.framework/SDL2"
echo "SDL for macOS in $out"
