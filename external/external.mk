include $(sort $(wildcard $(BR2_EXTERNAL_EMBEROS_PATH)/package/*/*.mk))

EMBEROS_BOARD = $(BR2_EXTERNAL_EMBEROS_PATH)/board/rg34xx

# The RG34XX device trees (from ROCKNIX) are not in mainline yet: drop them
# into the kernel tree next to the RG35XX ones they #include, and stage the
# panel init sequence so it can be built into the kernel (the panel driver
# probes before the rootfs is mounted). This runs before every kernel build, not
# once after patching, so a build directory from an older checkout picks up
# device trees and panels added since.
define EMBEROS_LINUX_ADD_BOARD_FILES
	cp $(EMBEROS_BOARD)/dts/*.dts $(@D)/arch/arm64/boot/dts/allwinner/
	for d in $(EMBEROS_BOARD)/dts/*.dts; do \
		n=$$(basename $$d .dts); \
		grep -q "$$n.dtb" $(@D)/arch/arm64/boot/dts/allwinner/Makefile || \
			echo "dtb-\$$(CONFIG_ARCH_SUNXI) += $$n.dtb" >> $(@D)/arch/arm64/boot/dts/allwinner/Makefile; \
	done
	mkdir -p $(@D)/external-firmware/panels
	cp $(EMBEROS_BOARD)/firmware/panels/*.panel $(@D)/external-firmware/panels/
endef
LINUX_PRE_BUILD_HOOKS += EMBEROS_LINUX_ADD_BOARD_FILES

# The handheld as a Bluetooth controller for a computer (ember-gamepad): BlueZ
# holds each notification back 10 ms, in case more follow to send in one
# packet, when the other side can take several at once (Linux computers can).
# That is most of a frame of lag on every button press: send them at once.
# Before every build, so an existing build directory gets it as well (after
# "make bluez5_utils-rebuild").
define EMBEROS_BLUEZ_NOTIFY_AT_ONCE
	grep -Eq '^#define NFY_MULT_TIMEOUT (10|0)$$' $(@D)/src/shared/gatt-server.c || \
		{ echo "ember: NFY_MULT_TIMEOUT changed in BlueZ, see external.mk"; exit 1; }
	$(SED) 's/^#define NFY_MULT_TIMEOUT 10$$/#define NFY_MULT_TIMEOUT 0/' $(@D)/src/shared/gatt-server.c
endef
BLUEZ5_UTILS_PRE_BUILD_HOOKS += EMBEROS_BLUEZ_NOTIFY_AT_ONCE
