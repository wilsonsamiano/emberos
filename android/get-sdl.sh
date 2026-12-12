#!/bin/sh
# Downloads the sources of SDL2, SDL2_image and SDL2_ttf into android/sdl,
# which the Android build compiles into the app (app/src/main/cpp/CMakeLists.txt).
#   android/get-sdl.sh
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu
SDL=2.32.10 IMG=2.8.12 TTF=2.24.0
out=$(cd "$(dirname "$0")" && pwd)/sdl
mkdir -p "$out"
if [ "$(cat "$out/.versions" 2>/dev/null)" = "$SDL $IMG $TTF" ]; then echo "SDL sources already in $out"; exit 0; fi
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for x in "SDL SDL2 $SDL" "SDL_image SDL2_image $IMG" "SDL_ttf SDL2_ttf $TTF"; do
    set -- $x
    curl -fsSL -o "$tmp/$2.tar.gz" "https://github.com/libsdl-org/$1/releases/download/release-$3/$2-$3.tar.gz"
    tar -xzf "$tmp/$2.tar.gz" -C "$tmp"
    rm -rf "${out:?}/$2"
    mv "$tmp/$2-$3" "$out/$2"
done
# SDL_ttf's release has FreeType in it; check, as the build needs it
[ -f "$out/SDL2_ttf/external/freetype/CMakeLists.txt" ] || { echo "SDL2_ttf $TTF came without FreeType" >&2; exit 1; }
echo "$SDL $IMG $TTF" > "$out/.versions"
echo "SDL sources in $out"
