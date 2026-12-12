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
