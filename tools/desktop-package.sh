#!/bin/bash
# tools/desktop-package.sh - package the Ember Linux desktop app into a portable
# standalone distribution (tar.gz and AppImage if appimagetool is available).
set -e

TOP=$(cd "$(dirname "$0")/.." && pwd)
DESKTOP=${TOP}/output/desktop
OUT=${TOP}/output
RELEASE=${TOP}/output/release
APPDIR=${OUT}/Ember.AppDir

echo "==> Building desktop app if needed..."
make -C "$TOP" desktop EMULATORS=no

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
    mkdir -p "$APPDIR"/usr/lib
    cp -a "$DESKTOP"/lib/ember "$APPDIR"/usr/lib/
fi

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
export LD_LIBRARY_PATH="${HERE}/usr/lib:${HERE}/usr/lib/ember:${LD_LIBRARY_PATH}"
exec "${HERE}/usr/bin/ember" "$@"
EOF
chmod +x "$APPDIR"/AppRun

# Create portable tar.gz
ARCH=$(uname -m)
VERSION=$(git -C "$TOP" describe --always --dirty 2>/dev/null || echo "latest")
TAR_NAME="ember-desktop-${VERSION}-linux-${ARCH}.tar.gz"
echo "==> Packing portable tarball: $RELEASE/$TAR_NAME..."
tar -czf "$RELEASE/$TAR_NAME" -C "$OUT" Ember.AppDir

# If appimagetool is present, also create .AppImage
if command -v appimagetool >/dev/null 2>&1; then
    echo "==> Creating AppImage..."
    ARCH=$ARCH appimagetool "$APPDIR" "$RELEASE/Ember-${VERSION}-${ARCH}.AppImage"
else
    echo "==> Note: appimagetool not found; skipped AppImage generation."
    echo "    Portable package ready at: $RELEASE/$TAR_NAME"
fi

echo "==> Linux package build complete."
