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

# ScreenScraper developer ID for ember-ss (from the environment or the
# untracked file screenscraper-dev; never in the repository)
sh "$REPO/tools/ss-devid.sh" "$TARGET_DIR/etc/ember/screenscraper-dev"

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

# Network share (ember-share): the "ember" account for SFTP. uid 0 so it can
# write to the exFAT games card; its shell (ember-share-shell) runs only the
# SFTP server. No password until ember-share sets the device's own.
for f in passwd shadow; do sed -i '/^ember:/d' "$TARGET_DIR/etc/$f"; done
echo 'ember:x:0:0:Ember network share:/roms:/usr/libexec/ember-share-shell' >> "$TARGET_DIR/etc/passwd"
echo 'ember:*:::::::' >> "$TARGET_DIR/etc/shadow"
grep -qx /usr/libexec/ember-share-shell "$TARGET_DIR/etc/shells" 2>/dev/null || \
	echo /usr/libexec/ember-share-shell >> "$TARGET_DIR/etc/shells"
# root must never log in with a password over the network: dropbear refuses a
# blank one, and with the share on it runs without -g (see S50sshd)
if ! grep -qE '^root:(|\*|!.*):' "$TARGET_DIR/etc/shadow"; then
	echo "ERROR: root has a password; Network share's SSH would accept it" >&2
	exit 1
fi

# Out-of-tree modules (the gamepad driver) aren't rebuilt when the kernel is, and
# the kernel then refuses them: no buttons. Stop rather than ship that.
SYMVERS="$(ls -d "$BUILD_DIR"/linux-[0-9]*/Module.symvers 2>/dev/null | tail -1)"
MODPROBE="$HOST_DIR/sbin/modprobe"
if [ -f "$SYMVERS" ] && [ -x "$MODPROBE" ]; then
	for ko in $(find "$TARGET_DIR/lib/modules" -path '*/updates/*' -name '*.ko'); do
		bad="$("$MODPROBE" --dump-modversions "$ko" | awk '
			NR == FNR { crc[$2] = $1; next }
			!($2 in crc) || differs($1, crc[$2]) { print $2 }
			function differs(a, b) { return tolower(a) != tolower(b) }' "$SYMVERS" - | head -3 | tr '\n' ' ')"
		if [ -n "$bad" ]; then
			echo "ERROR: $(basename "$ko") doesn't match this kernel ($bad)" >&2
			echo "run: make rocknix-joypad-rebuild && make" >&2
			exit 1
		fi
	done
fi
