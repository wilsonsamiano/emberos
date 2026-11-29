#!/bin/sh
# Called by Buildroot with TARGET_DIR as $1.
set -e
TARGET_DIR="$1"
REPO="$(cd "$(dirname "$0")/../../.." && pwd)"
mkdir -p "$TARGET_DIR/roms" "$TARGET_DIR/sd2"
VER="$(date +%Y.%m.%d-%H%M)"
REV="$(git -C "$REPO" rev-parse --short HEAD 2>/dev/null || true)"
echo "$VER${REV:+ ($REV)}" > "$TARGET_DIR/etc/emberos-version"
echo "Ember OS $VER for Anbernic RG34XX" > "$TARGET_DIR/etc/emberos-release"

# who we are, for programs that ask (PortMaster's ports read NAME)
rm -f "$TARGET_DIR/etc/os-release"
printf 'NAME=EmberOS\nID=emberos\nVERSION="%s"\nVERSION_ID=%s\nPRETTY_NAME="Ember OS %s"\n' \
	"$VER" "$VER" "$VER" > "$TARGET_DIR/usr/lib/os-release"
ln -sf ../usr/lib/os-release "$TARGET_DIR/etc/os-release"

# PortMaster runs from here inside a port's own mount namespace (ember-port)
mkdir -p "$TARGET_DIR/opt/tools/PortMaster"

# RTL8821CS Bluetooth needs its config file; linux-firmware ships it only as a
# link to rtl8761b_config.bin, which Buildroot's firmware list leaves out.
FW="$TARGET_DIR/lib/firmware/rtl_bt"
if [ -d "$FW" ] && [ ! -e "$FW/rtl8821cs_config.bin" ]; then
	SRC="$(ls -d "$BUILD_DIR"/linux-firmware-*/rtl_bt 2>/dev/null | tail -1)"
	[ -f "$SRC/rtl8761b_config.bin" ] && cp "$SRC/rtl8761b_config.bin" "$FW/rtl8821cs_config.bin"
fi

# Developer SSH: our init script replaces Buildroot's. The build PC's key is
# added only for developer builds (EMBER_RELEASE unset and .dev key present).
rm -f "$TARGET_DIR/etc/init.d/S50dropbear"
rm -rf "$TARGET_DIR/root/.ssh"
if [ -z "$EMBER_RELEASE" ] && [ -f "$REPO/.dev/emberos_ed25519.pub" ]; then
	mkdir -p "$TARGET_DIR/root/.ssh"
	chmod 700 "$TARGET_DIR/root/.ssh"
	install -m 600 "$REPO/.dev/emberos_ed25519.pub" "$TARGET_DIR/root/.ssh/authorized_keys"
fi
