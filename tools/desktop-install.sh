#!/bin/sh
# install.sh - puts this unpacked Ember in your home folder and in the app
# menu. Nothing outside your home folder is touched and no password is needed.
#   ./install.sh            install, or update an earlier install
#   ./install.sh --remove   take it away again (games and saves stay)
set -e
[ "$(id -u)" != 0 ] || { echo "Run this as yourself, without sudo." >&2; exit 1; }
HERE=$(cd "$(dirname "$0")" && pwd)
DATA=${XDG_DATA_HOME:-$HOME/.local/share}
APP=$DATA/ember-app
MENU=$DATA/applications/ember.desktop
ICON=$DATA/icons/hicolor/512x512/apps/ember.png
BIN=$HOME/.local/bin/ember

if [ "${1:-}" = --remove ]; then
	rm -rf "$APP"
	rm -f "$MENU" "$ICON"
	[ "$(readlink "$BIN" 2>/dev/null)" != "$APP/AppRun" ] || rm -f "$BIN"
	echo "Ember is removed. Your games and saves are still in the games folder (~/Ember)."
	exit 0
fi

if [ ! -x "$HERE/AppRun" ] || [ "$HERE" = "$APP" ]; then
	echo "Run install.sh from the folder you unpacked the download into." >&2
	exit 1
fi
mkdir -p "${APP%/*}" "${MENU%/*}" "${ICON%/*}" "${BIN%/*}"
rm -rf "$APP.new"
cp -a "$HERE" "$APP.new"
rm -rf "$APP"
mv "$APP.new" "$APP"
cp "$APP/ember.png" "$ICON"
# (an ember someone else put there stays)
if [ ! -e "$BIN" ] || [ "$(readlink "$BIN")" = "$APP/AppRun" ]; then ln -sfn "$APP/AppRun" "$BIN"; fi
cat > "$MENU" <<EOF
[Desktop Entry]
Type=Application
Name=Ember
Comment=Play your retro games
Exec="$APP/AppRun"
Icon=$ICON
Terminal=false
Categories=Game;Emulator;
Keywords=retro;games;emulator;console;
EOF
command -v update-desktop-database >/dev/null && update-desktop-database "${MENU%/*}" 2>/dev/null || true
echo "Ember is installed. Open it from your app menu (Ember)."
echo "Games go in ~/Ember, one folder for each console."
