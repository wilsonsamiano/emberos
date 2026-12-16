#!/bin/bash
# tools/macos-package.sh - builds Ember for macOS and packs it as Ember.app in
# a .dmg: one app for Apple (arm64) and Intel (x86_64) Macs.
#
#   tools/macos-package.sh            on a Mac with Xcode's command line tools
#                                     (xcode-select --install)
#
# Out: output/macos/Ember.app and output/release/ember-macos-<version>.dmg.
# MAC_SDL=<folder> uses SDL frameworks from there instead of downloading them
# (launcher/macos/get-sdl.sh). MAC_ARCHS="-arch arm64" builds for one kind only.
#
# The app is NOT signed with an Apple Developer ID or notarized, only signed
# "ad hoc" (Apple chips refuse to run code with no signature at all). So
# macOS warns the first time it is opened; see the "If Ember won't open" file
# that goes into the .dmg. Ember's own RetroArch and its cores go into
# Contents/Resources/lib/ember (tools/retroarch-bundle.sh, which needs full
# Xcode; MAC_RETROARCH=0 leaves them out). The other emulators aren't
# included: Ember finds Dolphin, PCSX2... in /Applications and ~/Applications.
#
# SPDX-License-Identifier: GPL-2.0-or-later
set -euo pipefail

TOP=$(cd "$(dirname "$0")/.." && pwd)
OUT=$TOP/output/macos
STAGE=$OUT/stage
APP=$OUT/Ember.app
C=$APP/Contents
RELEASE=$TOP/output/release

if [ "$(uname -s)" != Darwin ]; then
    echo "macos-package.sh must run on a Mac (it needs Apple's compiler, lipo, codesign and hdiutil)." >&2
    exit 1
fi

VERSION=${VERSION:-$(git -C "$TOP" describe --tags --always --dirty 2>/dev/null || echo development)}
# Info.plist wants numbers: 0.3.0-alpha-12-gabc -> 0.3.0
SHORT=$(printf '%s' "$VERSION" | sed -n 's/^v\{0,1\}\([0-9][0-9]*\(\.[0-9][0-9]*\)\{0,2\}\).*/\1/p')
SHORT=${SHORT:-0.0.0}

SDL=${MAC_SDL:-$TOP/launcher/macos/sdl}
[ -d "$SDL/SDL2_image.framework" ] || "$TOP/launcher/macos/get-sdl.sh" "$SDL"

ARCHS=${MAC_ARCHS:--arch arm64 -arch x86_64}
MIN=-mmacosx-version-min=10.13          # (Apple chips: 11.0, which clang picks for that half)
CFLAGS="-O2 $ARCHS $MIN -Wno-unknown-warning-option"
WARN="-std=gnu11 -Wall -Wextra"
SDLF="-F$SDL -I$SDL/SDL2.framework/Headers -I$SDL/SDL2_ttf.framework/Headers -I$SDL/SDL2_image.framework/Headers"
# the frameworks travel in Ember.app/Contents/Frameworks, beside MacOS/
SDLL="-F$SDL -framework SDL2 -framework SDL2_ttf -framework SDL2_image -Wl,-rpath,@executable_path/../Frameworks -lm"

echo "==> Building Ember $VERSION for macOS ($ARCHS)"
rm -rf "$STAGE" "$APP"
# the Linux app's programs, with Apple's compiler and SDL's frameworks
# (PKG_CONFIG=false: no Homebrew libraries, they are for one kind of Mac only)
L=$TOP/launcher
make -C "$L" -B ember-desktop ember-players ember-scrape CC=clang PKG_CONFIG=false CFLAGS="$CFLAGS" \
     LDFLAGS="$ARCHS $MIN" EMBER_CFLAGS="$WARN $SDLF" EMBER_LIBS="$SDLL" VERSION="$VERSION"
# what "make install-desktop" puts in share/ember (keep the two in step;
# that one uses GNU install -D, which macOS doesn't have)
S=$STAGE/share/ember
mkdir -p "$STAGE/bin" "$S"/{icons/hd,lang,sounds,themes,rumble,fonts,bin}
cp "$L/ember-desktop" "$STAGE/bin/ember"
cp "$L/ember-players" "$L/ember-scrape" "$STAGE/bin/"
cp "$L"/icons/png/*.png "$S/icons/"
cp "$L"/icons/png-hd/*.png "$S/icons/hd/"
cp "$L"/lang/*.txt "$S/lang/"
cp "$L"/sounds/*.wav "$S/sounds/"
cp -R "$L/themes/." "$S/themes/"
cp -R "$L/rumble/." "$S/rumble/"
cp "$L"/fonts/* "$S/fonts/"
cat "$TOP/external/board/rg34xx/rootfs-overlay/etc/ember/systems.cfg" "$L/systems-desktop.cfg" > "$S/systems.cfg"
cp "$L/emulators.cfg" "$S/"
cp "$L/ember-players" "$L/ember-scrape" "$S/bin/"
for p in ember-media ember-netplay; do cp "$TOP/external/board/rg34xx/rootfs-overlay/usr/bin/$p" "$S/bin/"; done
chmod 755 "$S"/bin/*
make -C "$TOP/games" install-desktop CC=clang PKG_CONFIG=false CFLAGS="$CFLAGS" LDFLAGS="$ARCHS $MIN" \
     SDLFLAGS="$SDLF" SDLLIBS="$SDLL" PREFIX="$STAGE" BUILD="$OUT/games-build"

echo "==> Ember.app"
mkdir -p "$C/MacOS" "$C/Resources/share" "$C/Frameworks"
# the programs: Ember, its helpers and games (found through PATH, which
# starts with this folder)
cp "$STAGE"/bin/* "$C/MacOS/"
cp -R "$STAGE/share/ember" "$C/Resources/share/ember"
for f in SDL2 SDL2_ttf SDL2_image; do ditto "$SDL/$f.framework" "$C/Frameworks/$f.framework"; done

# the icon, from the brand's 1024 px picture
ICONSET=$OUT/ember.iconset
rm -rf "$ICONSET"; mkdir -p "$ICONSET"
SRC=$TOP/branding/png/ember-os-icon-1024.png
for s in 16 32 128 256 512; do
    sips -z $s $s "$SRC" --out "$ICONSET/icon_${s}x${s}.png" >/dev/null
    sips -z $((s * 2)) $((s * 2)) "$SRC" --out "$ICONSET/icon_${s}x${s}@2x.png" >/dev/null
done
iconutil -c icns "$ICONSET" -o "$C/Resources/ember.icns"

cat > "$C/Info.plist" << EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleDevelopmentRegion</key>     <string>en</string>
    <key>CFBundleExecutable</key>            <string>ember</string>
    <key>CFBundleIdentifier</key>            <string>org.emberos.launcher</string>
    <key>CFBundleInfoDictionaryVersion</key> <string>6.0</string>
    <key>CFBundleName</key>                  <string>Ember</string>
    <key>CFBundleDisplayName</key>           <string>Ember</string>
    <key>CFBundleIconFile</key>              <string>ember</string>
    <key>CFBundlePackageType</key>           <string>APPL</string>
    <key>CFBundleShortVersionString</key>    <string>${SHORT}</string>
    <key>CFBundleVersion</key>               <string>${VERSION}</string>
    <key>LSMinimumSystemVersion</key>        <string>10.13</string>
    <key>LSApplicationCategoryType</key>     <string>public.app-category.games</string>
    <key>NSHighResolutionCapable</key>       <true/>
    <key>NSSupportsAutomaticGraphicsSwitching</key> <true/>
    <key>NSHumanReadableCopyright</key>      <string>GPL-2.0-or-later</string>
</dict>
</plist>
EOF

# Ember's own RetroArch (SELECT + R2 steps through fast-forward speeds) and cores
if [ "${MAC_RETROARCH:-1}" != 0 ]; then
    "$TOP/tools/retroarch-bundle.sh" macos "$C/Resources/lib/ember"
fi

# ad hoc: no Apple account behind it, but Apple chips need some signature
codesign --force --deep --sign - "$APP"
codesign --verify --deep --strict "$APP"

echo "==> Checks"
for b in "$C/MacOS/ember" "$C/Frameworks/SDL2.framework/SDL2" "$C/Resources/lib/ember/RetroArch.app/Contents/MacOS/RetroArch"; do [ -f "$b" ] || continue; echo "$(basename "$b"): $(lipo -archs "$b")"; done
"$C/MacOS/ember" --version

echo "==> Disk image"
mkdir -p "$RELEASE"
DMGROOT=$OUT/dmg
rm -rf "$DMGROOT"; mkdir -p "$DMGROOT"
ditto "$APP" "$DMGROOT/Ember.app"
ln -s /Applications "$DMGROOT/Applications"
cat > "$DMGROOT/If Ember won't open.txt" << 'EOF'
Ember isn't signed with an Apple developer account yet, so macOS
won't open it with a double-click the first time.

1. Drag Ember into Applications.
2. Double-click it. macOS says it can't check it for malware: press Done
   (or OK).
3. Open System Settings > Privacy & Security, scroll down, and press
   "Open Anyway" next to Ember. Confirm with your password.
   (macOS 14 and older: Control-click Ember in Applications, pick Open,
   then Open again.)

If macOS says Ember "is damaged", run this once in Terminal:
    xattr -dr com.apple.quarantine /Applications/Ember.app

Emulators: older consoles play through RetroArch, which comes inside
Ember. For newer consoles install Dolphin, PCSX2, Azahar and others into
Applications, and open each one once from Finder before playing, so macOS
lets Ember start it.
Your games go in the Ember folder in your home folder; Ember's settings are
in ~/Library/Application Support/Ember.
EOF
DMG=$RELEASE/ember-macos-$VERSION.dmg
rm -f "$DMG"
hdiutil create -quiet -volname "Ember" -srcfolder "$DMGROOT" -ov -format UDZO "$DMG"
echo "==> $DMG"
