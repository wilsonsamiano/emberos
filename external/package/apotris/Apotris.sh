#!/bin/sh
# Built into Ember OS: Apotris (AGPL-3.0, source: https://gitea.com/akouzoukos/apotris)
# Runs from its own folder on the games card, where it keeps Apotris.sav,
# with the game's sounds and shaders linked in from the system.
D=/roms/.ember/apotris
mkdir -p "$D" && cd "$D" || exit 1
[ "$(readlink assets)" = /usr/share/apotris/assets ] || { rm -rf assets; ln -s /usr/share/apotris/assets assets; }
exec /usr/bin/apotris
