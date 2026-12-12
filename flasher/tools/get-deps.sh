#!/bin/sh
# Builds the libraries the ready-to-run downloads carry inside them (xz,
# zlib, SDL2, SDL2_ttf with its own FreeType), as static libraries in
# deps/<system>, so the programs need nothing installed:
#   sh tools/get-deps.sh linux      (on Linux)
#   sh tools/get-deps.sh windows    (on Linux, with MinGW: x86_64-w64-mingw32-gcc)
#   sh tools/get-deps.sh macos      (on a Mac: arm64 + x86_64 in one)
# Then: make package TARGET=<system>. Needs cmake, curl and a C compiler.
# Linux also needs the X11/Wayland headers SDL loads at run time (see
# .github/workflows/flasher-release.yml for the list).
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu
target=${1:?linux, windows or macos}
cd "$(dirname "$0")/.."
here=$(pwd)
prefix="$here/deps/$target"
work="$here/build/deps-$target"
mkdir -p "$prefix" "$work/src"

# name, version, URL, SHA-256
XZ="xz 5.8.1 https://github.com/tukaani-project/xz/releases/download/v5.8.1/xz-5.8.1.tar.gz 507825b599356c10dca1cd720c9d0d0c9d5400b9de300af00e4d1ea150795543"
ZLIB="zlib 1.3.1 https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz 9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23"
SDL="SDL2 2.32.10 https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10.tar.gz 5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165"
TTF="SDL2_ttf 2.24.0 https://github.com/libsdl-org/SDL_ttf/releases/download/release-2.24.0/SDL2_ttf-2.24.0.tar.gz 0b2bf1e7b6568adbdbc9bb924643f79d9dedafe061fa1ed687d1d9ac4e453bfd"

sha256() { if command -v sha256sum >/dev/null; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi; }

# fetch "name version url sha" -> unpacked source folder
fetch() {
    set -- $1
    tgz="$work/src/$(basename "$3")"
    [ -f "$tgz" ] || curl -fsSL --retry 3 -o "$tgz" "$3"
    got=$(sha256 "$tgz")
    [ "$got" = "$4" ] || { echo "$tgz: SHA-256 is $got, expected $4" >&2; rm -f "$tgz"; exit 1; }
    dir="$work/src/$1-$2"
    [ -d "$dir" ] || tar -xzf "$tgz" -C "$work/src"
    echo "$dir"
}

cmake_args="-DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$prefix -DCMAKE_PREFIX_PATH=$prefix
            -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DBUILD_SHARED_LIBS=OFF -DCMAKE_INSTALL_LIBDIR=lib
            -DCMAKE_POLICY_VERSION_MINIMUM=3.5"
case $target in
windows)
    cmake_args="$cmake_args -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc
                -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres
                -DCMAKE_FIND_ROOT_PATH=/usr/x86_64-w64-mingw32 -DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER
                -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY" ;;
macos)
    cmake_args="$cmake_args -DCMAKE_OSX_ARCHITECTURES=arm64;x86_64 -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0" ;;
linux) ;;
*) echo "unknown system $target" >&2; exit 2 ;;
esac

build() {  # build <source dir> <name> [cmake options...]
    src=$1; name=$2; shift 2
    echo "== $name"
    cmake -S "$src" -B "$work/$name" $cmake_args "$@" >"$work/$name.log" 2>&1 ||
        { tail -30 "$work/$name.log"; exit 1; }
    cmake --build "$work/$name" --parallel 4 >>"$work/$name.log" 2>&1 || { tail -40 "$work/$name.log"; exit 1; }
    cmake --install "$work/$name" >>"$work/$name.log" 2>&1 || { tail -20 "$work/$name.log"; exit 1; }
}

build "$(fetch "$XZ")" xz -DXZ_NLS=OFF -DXZ_TOOL_XZ=OFF -DXZ_TOOL_XZDEC=OFF -DXZ_TOOL_LZMADEC=OFF \
      -DXZ_TOOL_LZMAINFO=OFF -DXZ_TOOL_SCRIPTS=OFF -DXZ_DOC=OFF -DXZ_THREADS=no -DBUILD_TESTING=OFF
build "$(fetch "$ZLIB")" zlib -DZLIB_BUILD_EXAMPLES=OFF -DINSTALL_PKGCONFIG_DIR="$prefix/lib/pkgconfig"
# zlib's cmake always builds a shared library as well: keep only the static one
rm -f "$prefix"/lib/libz.so* "$prefix"/lib/libz.dylib "$prefix"/lib/libz*.dll.a "$prefix"/bin/zlib*.dll
[ -f "$prefix/lib/libzlibstatic.a" ] && cp "$prefix/lib/libzlibstatic.a" "$prefix/lib/libz.a"
sed 's/-lzlib *$/-lz/' "$prefix/lib/pkgconfig/zlib.pc" > "$prefix/zlib.pc.tmp"
mv "$prefix/zlib.pc.tmp" "$prefix/lib/pkgconfig/zlib.pc"

# SDL: video, events and controllers only; X11/Wayland/GL are loaded at run time
build "$(fetch "$SDL")" sdl -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=OFF -DSDL_AUDIO=OFF \
      -DSDL_RENDER_D3D=ON -DSDL_SENSOR=OFF -DSDL_POWER=OFF -DSDL_HAPTIC=OFF -DSDL_LOCALE=ON
build "$(fetch "$TTF")" ttf -DSDL2TTF_VENDORED=ON -DSDL2TTF_HARFBUZZ=OFF -DSDL2TTF_SAMPLES=OFF \
      -DSDL2TTF_INSTALL=ON
echo "Done: $prefix"
