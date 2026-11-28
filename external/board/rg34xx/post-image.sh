#!/bin/sh
# Called by Buildroot with BINARIES_DIR as $1.
set -e
BOARD_DIR="$(dirname "$0")"
cp "$BOARD_DIR/extlinux.conf" "$BINARIES_DIR/extlinux.conf"
exec support/scripts/genimage.sh -c "$BOARD_DIR/genimage.cfg"
