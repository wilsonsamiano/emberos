#!/bin/sh
# Packs the built Ember Flasher into a ready-to-run download in dist/:
#   linux    ember-flasher-linux-x86_64.tar.gz  (folder with both programs)
#   windows  ember-flasher-windows-x86_64.zip   (folder with both .exe)
#   macos    ember-flasher-macos.dmg            (Ember Flasher.app, ad-hoc signed)
# Run through "make package TARGET=...", after "sh tools/get-deps.sh TARGET".
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu
target=${1:?linux, windows or macos}
version=${2:-development}
cd "$(dirname "$0")/.."
root=$(cd .. && pwd)
font="$root/launcher/fonts/DejaVuSans-Bold.ttf"
mkdir -p dist
rm -rf build/pkg
mkdir -p build/pkg

readme() {   # $1 = where, $2 = how to start it
    cat > "$1" <<EOF
Ember Flasher $version
Writes Ember OS to a microSD card or USB drive.

$2

It downloads the newest Ember OS for the handheld you pick, or writes an
image file you already have (.img, .img.xz, .img.gz, .iso), then reads the
card back to check it. Only removable drives are offered; the disk your
computer runs from never is.

It updates itself: when a newer version is out, a button offers it.

Source and help: https://github.com/wilsonsamiano/emberos/tree/main/flasher
License: GPL-2.0-or-later. The font is DejaVu Sans (free license, see
https://dejavu-fonts.github.io/License.html).
EOF
}

case "$target" in
linux)
    d=build/pkg/ember-flasher
    mkdir -p "$d"
    cp ember-flasher ember-flasher-gui "$font" data/ember-mark.bmp "$d/"
    readme "$d/README.txt" "Start it: double-click ember-flasher-gui, or run ./ember-flasher-gui.
Writing asks for your password (pkexec, which every desktop has).
Command line: ./ember-flasher --help"
    out=dist/ember-flasher-linux-x86_64.tar.gz
    tar -C build/pkg -czf "$out" ember-flasher
    ;;
windows)
    d=build/pkg/ember-flasher
    mkdir -p "$d"
    cp ember-flasher.exe ember-flasher-gui.exe "$font" data/ember-mark.bmp "$d/"
    mv "$d/ember-flasher-gui.exe" "$d/Ember Flasher.exe"
    readme "$d/README.txt" "Start it: double-click \"Ember Flasher.exe\" and answer Yes when Windows
asks for administrator rights (writing a card needs them).
Windows 10 or newer. The first time, Windows SmartScreen may say it
doesn't know this app: click \"More info\", then \"Run anyway\".
Command line: ember-flasher.exe --help"
    sed -i 's/$/\r/' "$d/README.txt"
    out=dist/ember-flasher-windows-x86_64.zip
    rm -f "$out"
    (cd build/pkg && zip -qr "../../$out" ember-flasher)
    ;;
macos)
    app="build/pkg/Ember Flasher.app"
    mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources"
    cp ember-flasher-gui ember-flasher "$app/Contents/MacOS/"
    cp "$font" data/ember-mark.bmp "$app/Contents/Resources/"
    # the icon, from the 512 px Ember mark
    set=build/pkg/ember.iconset
    mkdir -p "$set"
    for s in 16 32 128 256 512; do
        sips -z $s $s "$root/branding/png/ember-os-icon-512.png" --out "$set/icon_${s}x${s}.png" >/dev/null
        d2=$((s * 2)); [ $d2 -le 512 ] && sips -z $d2 $d2 "$root/branding/png/ember-os-icon-512.png" --out "$set/icon_${s}x${s}@2x.png" >/dev/null
    done
    iconutil -c icns "$set" -o "$app/Contents/Resources/ember-flasher.icns"
    short=$(printf '%s' "$version" | sed 's/^v//; s/[^0-9.].*//'); [ -n "$short" ] || short=0.0.0
    cat > "$app/Contents/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleName</key><string>Ember Flasher</string>
  <key>CFBundleDisplayName</key><string>Ember Flasher</string>
  <key>CFBundleIdentifier</key><string>io.github.wilsonsamiano.emberos.flasher</string>
  <key>CFBundleExecutable</key><string>ember-flasher-gui</string>
  <key>CFBundleIconFile</key><string>ember-flasher</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleShortVersionString</key><string>$short</string>
  <key>CFBundleVersion</key><string>$version</string>
  <key>LSMinimumSystemVersion</key><string>11.0</string>
  <key>NSHighResolutionCapable</key><true/>
  <key>NSRemovableVolumesUsageDescription</key><string>Ember Flasher writes Ember OS to the card you pick.</string>
</dict>
</plist>
EOF
    # no Apple developer certificate: ad-hoc signed, so Gatekeeper asks once
    codesign --force --deep --sign - "$app"
    # the app by itself, for updates from inside the app
    rm -f dist/ember-flasher-macos.zip
    ditto -c -k --keepParent "$app" dist/ember-flasher-macos.zip
    readme build/pkg/README.txt "Start it: drag Ember Flasher to Applications and open it. The first time,
macOS says it can't check the app: right-click it, choose Open, then Open
(or System Settings > Privacy & Security > Open Anyway).
Writing asks for an administrator password. macOS 11 or newer."
    ln -s /Applications build/pkg/Applications
    rm -rf "$set"
    out=dist/ember-flasher-macos.dmg
    rm -f "$out"
    hdiutil create -volname "Ember Flasher" -srcfolder build/pkg -fs HFS+ -format UDZO -ov "$out" >/dev/null
    ;;
*) echo "unknown target $target" >&2; exit 2 ;;
esac
echo "$out"
