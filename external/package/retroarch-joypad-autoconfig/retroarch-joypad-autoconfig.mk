RETROARCH_JOYPAD_AUTOCONFIG_VERSION = 0a675f2e98bd43d2eff088a2dd580797d3a8e89f
RETROARCH_JOYPAD_AUTOCONFIG_SITE = $(call github,libretro,retroarch-joypad-autoconfig,$(RETROARCH_JOYPAD_AUTOCONFIG_VERSION))
RETROARCH_JOYPAD_AUTOCONFIG_LICENSE = MIT

# Only the udev profiles; the EmberOS overlay adds "H700 Gamepad.cfg" on top.
define RETROARCH_JOYPAD_AUTOCONFIG_INSTALL_TARGET_CMDS
	mkdir -p $(TARGET_DIR)/usr/share/retroarch/autoconfig/udev
	cp -f $(@D)/udev/*.cfg $(TARGET_DIR)/usr/share/retroarch/autoconfig/udev/
endef

$(eval $(generic-package))
