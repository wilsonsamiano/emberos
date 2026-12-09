#!/bin/bash
# tools/macos-package.sh - package Ember into a macOS .app bundle and distributable zip
set -e

TOP=$(cd "$(dirname "$0")/.." && pwd)
DESKTOP=${TOP}/output/desktop
OUT=${TOP}/output
RELEASE=${TOP}/output/release
APP=${OUT}/Ember.app
CONTENTS=${APP}/Contents

# The bundle holds whatever output/desktop has. Built on Linux, that is a Linux
# program that no Mac can run, so build and package on a Mac.
if [ "$(uname -s)" != Darwin ]; then
    echo "macos-package.sh must run on a Mac: output/desktop here holds a $(uname -s) build, not a macOS one." >&2
    exit 1
fi
if ! file "$DESKTOP/bin/ember" 2>/dev/null | grep -q Mach-O; then
    echo "$DESKTOP/bin/ember is missing or isn't a macOS program; run 'make desktop' on this Mac first." >&2
    exit 1
fi

echo "==> Preparing macOS Ember.app bundle..."
rm -rf "$APP"
mkdir -p "$CONTENTS"/{MacOS,Resources/share/ember,Frameworks}
mkdir -p "$RELEASE"

# Info.plist
VERSION=$(git -C "$TOP" describe --always --dirty 2>/dev/null || echo "1.0")
cat > "$CONTENTS/Info.plist" << EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleDevelopmentRegion</key>
    <string>en</string>
    <key>CFBundleExecutable</key>
    <string>ember</string>
    <key>CFBundleIdentifier</key>
    <string>org.emberos.launcher</string>
    <key>CFBundleInfoDictionaryVersion</key>
    <string>6.0</string>
    <key>CFBundleName</key>
    <string>Ember</string>
    <key>CFBundlePackageType</key>
    <string>APPL</string>
    <key>CFBundleShortVersionString</key>
    <string>${VERSION}</string>
    <key>CFBundleVersion</key>
    <string>${VERSION}</string>
    <key>NSHighResolutionCapable</key>
    <true/>
    <key>NSHumanReadableCopyright</key>
    <string>GPL-2.0-or-later</string>
</dict>
</plist>
EOF

# Copy binaries
if [ -d "$DESKTOP/bin" ]; then
    cp -a "$DESKTOP"/bin/* "$CONTENTS/MacOS/"
fi

# Copy assets to Resources/share/ember
if [ -d "$DESKTOP/share/ember" ]; then
    cp -a "$DESKTOP"/share/ember/* "$CONTENTS/Resources/share/ember/"
fi

# Copy bundled RetroArch and cores to Frameworks/ember
if [ -d "$DESKTOP/lib/ember" ]; then
    mkdir -p "$CONTENTS/Frameworks/ember"
    cp -a "$DESKTOP"/lib/ember/* "$CONTENTS/Frameworks/ember/"
fi

# Archive .app into zip
ZIP_NAME="ember-macos-${VERSION}.zip"
echo "==> Creating macOS release archive: $RELEASE/$ZIP_NAME..."
(cd "$OUT" && zip -r -q "$RELEASE/$ZIP_NAME" Ember.app)

echo "==> macOS bundle complete: $RELEASE/$ZIP_NAME"
