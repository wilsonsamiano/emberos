#!/bin/bash
# tools/steamdeck-install.sh - Install Ember on Steam Deck / handheld Linux PCs
# Sets up desktop shortcuts and configures Ember to run seamlessly in Game Mode.
set -e

TOP=$(cd "$(dirname "$0")/.." && pwd)
BIN_DIR="${HOME}/.local/bin"
DESKTOP_DIR="${HOME}/.local/share/applications"
ICON_DIR="${HOME}/.local/share/pixmaps"
SHARE_DIR="${HOME}/.local/share/ember"

echo "==> Installing Ember for Steam Deck / Linux Handheld..."

mkdir -p "$BIN_DIR" "$DESKTOP_DIR" "$ICON_DIR" "$SHARE_DIR"

# Build desktop release if needed
if [ ! -f "$TOP/output/desktop/bin/ember" ]; then
    if ! command -v cc >/dev/null && ! command -v gcc >/dev/null; then
        echo "Ember isn't built yet, and this computer has no C compiler (a stock Steam Deck has none)." >&2
        echo "Build it on another Linux PC with 'make desktop' and copy this folder over, or use the portable Linux bundle." >&2
        exit 1
    fi
    echo "==> Building Ember desktop binaries..."
    make -C "$TOP" desktop EMULATORS=no
fi

# Copy files
echo "==> Copying binaries and assets..."
cp -a "$TOP"/output/desktop/bin/* "$BIN_DIR/"
[ -x "$BIN_DIR/ember-steam-shortcut" ] || install -m755 "$TOP/launcher/ember-steam-shortcut" "$BIN_DIR/"
cp -a "$TOP"/output/desktop/share/ember/* "$SHARE_DIR/"
cp "$TOP"/launcher/icons/png/brand-mark.png "$ICON_DIR/ember.png"

# Generate desktop launcher entry
cat > "$DESKTOP_DIR/ember.desktop" << EOF
[Desktop Entry]
Name=Ember
Comment=Retro gaming launcher and front-end
Exec=${BIN_DIR}/ember
Icon=ember
Terminal=false
Type=Application
Categories=Game;Emulator;
Keywords=retro;games;emulator;console;
StartupWMClass=ember
EOF
chmod +x "$DESKTOP_DIR/ember.desktop"

# An Ember shortcut on the Desktop. SteamOS keeps its own "Return to Gaming Mode"
# shortcut there; it is never touched.
if [ -d "${HOME}/Desktop" ]; then
    cp "$DESKTOP_DIR/ember.desktop" "${HOME}/Desktop/Ember.desktop"
    chmod +x "${HOME}/Desktop/Ember.desktop"

    # An earlier version of this script replaced SteamOS's "Return to Gaming Mode"
    # shortcut with one that opened Ember. Put SteamOS's command back in that one.
    GM="${HOME}/Desktop/Return to Gaming Mode.desktop"
    if [ -f "$GM" ] && grep -qx "Exec=${BIN_DIR}/ember" "$GM"; then
        echo "==> Repairing the Return to Gaming Mode shortcut..."
        cat > "$GM" << EOF
[Desktop Entry]
Name=Return to Gaming Mode
Exec=steamos-session-select gamescope
Icon=steamdeck-gaming-return
Terminal=false
Type=Application
EOF
        chmod +x "$GM"
    fi
fi

echo "==> Ember installed successfully!"
echo "    Executable: ${BIN_DIR}/ember"
echo "    Desktop File: ${DESKTOP_DIR}/ember.desktop"
echo ""
# Ember in Steam's library (and so in Game Mode), with its pictures. Steam
# rewrites its list of non-Steam games when it exits, so it is closed for a moment.
RESTART=""
if pgrep -x steam >/dev/null 2>&1 && [ -t 0 ]; then
    read -r -p "Add Ember to Steam? Steam closes for a moment and starts again. [Y/n] " yn
    case "$yn" in [nN]*) EMBER_NO_STEAM=1 ;; *) RESTART=--restart-steam ;; esac
fi
if [ "${EMBER_NO_STEAM:-}" = 1 ]; then
    echo "To add Ember to Steam later, run: $BIN_DIR/ember-steam-shortcut --restart-steam"
elif "$BIN_DIR/ember-steam-shortcut" --exe "$BIN_DIR/ember" $RESTART; then
    echo "    Back in Game Mode, Ember is in your library under Non-Steam."
else
    echo "Ember wasn't added to Steam (see above). Once Steam is closed, run:"
    echo "    $BIN_DIR/ember-steam-shortcut --exe $BIN_DIR/ember"
    echo "or add it yourself: Steam > Games > Add a Non-Steam Game to My Library > Ember."
fi
