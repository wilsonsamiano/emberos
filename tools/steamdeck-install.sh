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
    echo "==> Building Ember desktop binaries..."
    make -C "$TOP" desktop EMULATORS=no
fi

# Copy files
echo "==> Copying binaries and assets..."
cp -a "$TOP"/output/desktop/bin/* "$BIN_DIR/"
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

# Add "Return to Gaming Mode" shortcut on Desktop
if [ -d "${HOME}/Desktop" ]; then
    cat > "${HOME}/Desktop/Return to Gaming Mode.desktop" << EOF
[Desktop Entry]
Name=Return to Gaming Mode
Comment=Launch Ember Console
Exec=${BIN_DIR}/ember
Icon=ember
Terminal=false
Type=Application
Categories=Game;
StartupWMClass=ember
EOF
    chmod +x "${HOME}/Desktop/Return to Gaming Mode.desktop"
fi

echo "==> Ember installed successfully!"
echo "    Executable: ${BIN_DIR}/ember"
echo "    Desktop File: ${DESKTOP_DIR}/ember.desktop"
echo ""
echo "To add to Steam on Steam Deck:"
echo "1. Switch to Desktop Mode."
echo "2. Open Steam -> 'Games' menu -> 'Add a Non-Steam Game to My Library...'"
echo "3. Check 'Ember' and click 'Add Selected Programs'."
echo "4. Return to Gaming Mode and launch Ember with your controller!"
