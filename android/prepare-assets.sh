#!/bin/sh
# Ember's files for the Android app (its assets/ember): the launcher's pictures,
# fonts, languages, sounds, themes and rumble patterns, systems.cfg and
# emulators-android.cfg. Run by the Gradle build (app/build.gradle).
#   android/prepare-assets.sh OUT_DIR
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu
here=$(cd "$(dirname "$0")" && pwd)
l=$here/../launcher
out=$1/ember
rm -rf "$out"
mkdir -p "$out/icons/hd" "$out/lang" "$out/sounds" "$out/fonts"
cp "$l"/icons/png/*.png "$out/icons/"
cp "$l"/icons/png-hd/*.png "$out/icons/hd/"
cp "$l"/lang/*.txt "$out/lang/"
cp "$l"/sounds/*.wav "$out/sounds/"
cp "$l"/fonts/* "$out/fonts/"
cp -r "$l/themes" "$out/themes"
cp -r "$l/rumble" "$out/rumble"
# the handheld's consoles, and of the computer-only ones those an Android
# app can play (emulators-android.cfg)
{
    grep -v "^ports " "$here/../external/board/rg34xx/rootfs-overlay/etc/ember/systems.cfg"   # (no PortMaster on Android)
    echo "# Consoles played by apps of their own on Android (emulators-android.cfg)"
    grep -E '^(gc|wii|ps2|n3ds) ' "$l/systems-desktop.cfg"
} > "$out/systems.cfg"
cp "$here/emulators-android.cfg" "$out/"
