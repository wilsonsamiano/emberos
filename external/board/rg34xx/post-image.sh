#!/bin/sh
# Called by Buildroot with BINARIES_DIR as $1.
# One card image per device (devices.txt). They share the system (rootfs.ext4)
# and differ only in the device tree their BOOT partition loads. The RG34XX
# keeps the old names: boot.vfat and emberos-rg34xx.img.
set -e
BOARD_DIR="$(dirname "$0")"
BIN="$1"
CFG="$BIN/genimage-devices.cfg"
: > "$CFG"
# the panel's init sequence must be built into the kernel (linux-emberos.fragment):
# the panel driver asks for it before the rootfs is mounted
KCONFIG=$(ls "$BUILD_DIR"/linux-[0-9]*/.config 2>/dev/null | tail -1)
FW=$(sed -n 's/^CONFIG_EXTRA_FIRMWARE="\(.*\)"/\1/p' "$KCONFIG" 2>/dev/null)
grep -v '^#' "$BOARD_DIR/devices.txt" | while IFS='|' read -r id name status; do
	id=$(echo $id)
	[ -n "$id" ] || continue
	dtb="sun50i-h700-anbernic-$id.dtb"
	[ -f "$BIN/$dtb" ] || { echo "post-image: no $dtb, skipping $id" >&2; continue; }
	# the string before "panel-mipi-dpi-spi" in the panel's compatible list
	panel=$(tr '\0' '\n' < "$BIN/$dtb" | grep -a -x -B1 'panel-mipi-dpi-spi' | head -1 | grep -ao 'anbernic,[a-z0-9-]*')
	if [ -n "$KCONFIG" ] && [ -n "$panel" ]; then
		case " $FW " in
		*" panels/$panel.panel "*) ;;
		*) echo "post-image: $id needs panels/$panel.panel in CONFIG_EXTRA_FIRMWARE (linux-emberos.fragment), or its screen stays blank" >&2; exit 1 ;;
		esac
	fi
	if [ "$id" = rg34xx ]; then boot=boot.vfat; ext=extlinux.conf; else boot=boot-$id.vfat; ext=extlinux-$id.conf; fi
	sed "s|^  FDT .*|  FDT /$dtb|" "$BOARD_DIR/extlinux.conf" > "$BIN/$ext"
	cat >> "$CFG" <<EOC
image $boot {
	vfat {
		label = "BOOT"
		files = { "Image", "$dtb" }
		file extlinux/extlinux.conf { image = "$ext" }
	}
	size = 64M
}

image emberos-$id.img {
	hdimage {
		partition-table-type = "mbr"
		disk-signature = 0x454d4252
	}
	partition u-boot {
		in-partition-table = false
		image = "u-boot-sunxi-with-spl.bin"
		offset = 8K
		size = 1000K
	}
	partition boot {
		partition-type = 0xC
		bootable = true
		image = "$boot"
		offset = 1M
	}
	partition rootfs {
		partition-type = 0x83
		image = "rootfs.ext4"
	}
}

EOC
done
exec support/scripts/genimage.sh -c "$CFG"
