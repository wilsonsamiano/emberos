#!/bin/bash
# tools/desktop-package.sh - package the Ember Linux desktop app into a portable
# standalone distribution: a tar.gz and an AppImage (see make_appimage below).
# The libraries the app, RetroArch and the cores need are bundled in usr/lib,
# found through each binary's own RUNPATH, except the ones every desktop has
# and that must match the computer (glibc, graphics drivers, X11/Wayland,
# sound servers, udev/D-Bus, fonts, libstdc++). The package runs on systems
# whose glibc is at least the build's: "make package-desktop" builds it in
# Debian 12 (tools/desktop-container.sh) for that reason.
#   EMBER_DESKTOP_DIR   an app already built (default: build output/desktop)
#   APPIMAGE            no: only the tarball; required: fail if the AppImage fails
#   APPIMAGETOOL        the appimagetool to use (default: the PATH's, else downloaded)
set -e

TOP=$(cd "$(dirname "$0")/.." && pwd)
OUT=${TOP}/output
RELEASE=${OUT}/release
if [ -n "$EMBER_DESKTOP_DIR" ]; then
    DESKTOP=$EMBER_DESKTOP_DIR
    APPDIR=${DESKTOP}-pkg/Ember.AppDir
else
    DESKTOP=${OUT}/desktop
    APPDIR=${OUT}/Ember.AppDir
    echo "==> Building desktop app if needed..."
    make -C "$TOP" desktop EMULATORS=no
fi
command -v patchelf >/dev/null || { echo "patchelf is needed (make package-desktop has it in its container)"; exit 1; }

echo "==> Preparing AppDir at $APPDIR..."
rm -rf "$APPDIR"
mkdir -p "$APPDIR"/usr/{bin,lib,share}
mkdir -p "$RELEASE"

# Copy binaries
cp -a "$DESKTOP"/bin "$APPDIR"/usr/

# Copy shared data
cp -a "$DESKTOP"/share "$APPDIR"/usr/

# Copy bundled RetroArch and cores if built
if [ -d "$DESKTOP"/lib/ember ]; then
    cp -a "$DESKTOP"/lib/ember "$APPDIR"/usr/lib/
fi

# Libraries: everything the binaries need, followed through the libraries
# they bring, but not through the system's own (left to the computer)
SYSTEM='^(ld-linux.*|libc|libm|libmvec|libdl|libpthread|librt|libresolv|libutil|libanl|libnsl|libBrokenLocale'
SYSTEM+='|libgcc_s|libstdc\+\+|libGL|libGLX|libGLdispatch|libOpenGL|libEGL|libGLES.*|libgbm|libdrm|libvulkan'
SYSTEM+='|libwayland-.*|libX11|libX11-xcb|libxcb.*|libXau|libXdmcp|libasound|libpulse.*|libjack|libpipewire-.*'
SYSTEM+='|libdbus-1|libudev|libsystemd|libfontconfig|libfreetype|libharfbuzz|libexpat|libz|libuuid)\.so'
is_elf() { [ "$(head -c4 "$1" 2>/dev/null | tr -d '\0')" = $'\x7fELF' ]; }
declare -A bundled
bundle() {          # file: copies the libraries it needs into usr/lib
    local f=$1 name path
    while read -r name; do
        [[ $name =~ $SYSTEM ]] && continue
        [ -n "${bundled[$name]}" ] && continue
        bundled[$name]=1
        path=$(ldd "$f" | awk -v n="$name" '$1 == n { print $3 }')
        [ -f "$path" ] || { echo "    warning: $name (for ${f#$APPDIR/}) not found"; continue; }
        cp -L "$path" "$APPDIR/usr/lib/$name"
        chmod 755 "$APPDIR/usr/lib/$name"
        bundle "$path"
    done < <(readelf -d "$f" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p')
}
echo "==> Bundling libraries..."
mapfile -t ELFS < <(find "$APPDIR/usr/bin" "$APPDIR/usr/lib/ember" -type f 2>/dev/null | while read -r f; do is_elf "$f" && echo "$f"; done)
for f in "${ELFS[@]}"; do bundle "$f"; done
echo "    ${#bundled[@]} libraries: $(printf '%s ' "${!bundled[@]}" | tr ' ' '\n' | sort | tr '\n' ' ')"
# each binary finds them through its RUNPATH (no LD_LIBRARY_PATH, which the
# programs Ember starts - Steam, the desktop, other apps - would inherit)
for f in "${ELFS[@]}"; do
    patchelf --set-rpath "\$ORIGIN/$(realpath --relative-to="$(dirname "$f")" "$APPDIR/usr/lib")" "$f"
done
for f in "$APPDIR"/usr/lib/*.so*; do [ -f "$f" ] && patchelf --set-rpath '$ORIGIN' "$f"; done
GLIBC=$(for f in "${ELFS[@]}" "$APPDIR"/usr/lib/*.so*; do objdump -T "$f" 2>/dev/null | grep -o 'GLIBC_[0-9.]*'; done | sort -uV | tail -1)
echo "    needs ${GLIBC/_/ } or newer"

# Desktop metadata
cp "$APPDIR"/usr/share/applications/ember.desktop "$APPDIR"/
cp "$APPDIR"/usr/share/pixmaps/ember.png "$APPDIR"/

# AppRun launcher script
cat > "$APPDIR"/AppRun << 'EOF'
#!/bin/sh
SELF="$(readlink -f "$0")"
HERE="${SELF%/*}"
export PATH="${HERE}/usr/bin:${PATH}"
export EMBER_SHARE="${HERE}/usr/share/ember"
export EMBER_LIB="${HERE}/usr/lib/ember"
exec "${HERE}/usr/bin/ember" "$@"
EOF
chmod +x "$APPDIR"/AppRun

# Create portable tar.gz
ARCH=$(uname -m)
VERSION=${EMBER_PACKAGE_VERSION:-$(git -C "$TOP" describe --always --dirty 2>/dev/null || echo "latest")}
TAR_NAME="ember-desktop-${VERSION}-linux-${ARCH}.tar.gz"
echo "==> Packing portable tarball: $RELEASE/$TAR_NAME..."
tar -czf "$RELEASE/$TAR_NAME" -C "$(dirname "$APPDIR")" Ember.AppDir

# The AppImage: one file to download, mark as a program and run. appimagetool
# is the one in the PATH, else $APPIMAGETOOL, else AppImage's own build,
# downloaded once into output/tools (APPIMAGE=no skips all of this). It runs
# unpacked (APPIMAGE_EXTRACT_AND_RUN), so the build machine needs no FUSE.
# APPIMAGE=required makes a failure here fail the build. The AppImage holds
# AppImage's static runtime, so the computers running it need no libfuse2.
make_appimage() {
    local tool=${APPIMAGETOOL:-$(command -v appimagetool || true)}
    if [ -z "$tool" ]; then
        tool=$OUT/tools/appimagetool-$ARCH.AppImage
        if [ ! -x "$tool" ]; then
            echo "==> Downloading appimagetool..."
            mkdir -p "$OUT/tools"
            curl -fL --retry 3 -o "$tool.part" \
                "https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-$ARCH.AppImage" || return 1
            chmod +x "$tool.part" && mv "$tool.part" "$tool"
        fi
    fi
    # what appimaged and software centres show; AppStream wants a metainfo file
    mkdir -p "$APPDIR/usr/share/metainfo"
    cat > "$APPDIR/usr/share/metainfo/org.emberos.Ember.appdata.xml" <<META
<?xml version="1.0" encoding="UTF-8"?>
<component type="desktop-application">
  <id>org.emberos.Ember</id>
  <name>Ember</name>
  <summary>Play your retro games with a controller</summary>
  <metadata_license>CC0-1.0</metadata_license>
  <project_license>GPL-2.0-or-later</project_license>
  <launchable type="desktop-id">ember.desktop</launchable>
  <url type="homepage">https://github.com/wilsonsamiano/emberos</url>
  <description><p>A game launcher for controllers: retro consoles through RetroArch, newer ones through their own emulators, and Steam, GOG, Epic and Amazon games.</p></description>
  <content_rating type="oars-1.1"/>
</component>
META
    local out="$RELEASE/Ember-${VERSION}-${ARCH}.AppImage"
    echo "==> Creating AppImage $out..."
    APPIMAGE_EXTRACT_AND_RUN=1 ARCH=$ARCH "$tool" --no-appstream "$APPDIR" "$out" || return 1
    chmod +x "$out"
}
if [ "${APPIMAGE:-yes}" = no ]; then
    echo "    Portable package ready at: $RELEASE/$TAR_NAME (no AppImage: APPIMAGE=no)"
elif ! make_appimage; then
    echo "==> The AppImage couldn't be made; the tarball is ready: $RELEASE/$TAR_NAME"
    [ "${APPIMAGE:-}" != required ] || exit 1
fi

echo "==> Linux package build complete."
