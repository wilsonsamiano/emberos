LIBRETRO_BLUEMSX_VERSION = 75de53a3c851e1e951f09add6b59314cdf06b46b
LIBRETRO_BLUEMSX_SITE = $(call github,libretro,bluemsx-libretro,$(LIBRETRO_BLUEMSX_VERSION))
LIBRETRO_BLUEMSX_LICENSE = GPL-2.0

define LIBRETRO_BLUEMSX_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) -f Makefile.libretro platform=unix \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" LD="$(TARGET_CXX)"
endef

define LIBRETRO_BLUEMSX_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/bluemsx_libretro.so $(TARGET_DIR)/usr/lib/libretro/bluemsx_libretro.so
	# the free part of its system files, for ember-biosfree: the C-BIOS
	# machines (C-BIOS is BSD licensed, see its cbios.txt) and the ROM
	# databases. The other Machines need real MSX ROMs and are not shipped.
	rm -rf $(TARGET_DIR)/usr/share/ember/free-bios/msx
	mkdir -p $(TARGET_DIR)/usr/share/ember/free-bios/msx/Machines
	cp -r $(@D)/system/bluemsx/Databases $(TARGET_DIR)/usr/share/ember/free-bios/msx/
	cp -r "$(@D)/system/bluemsx/Machines/MSX - C-BIOS" "$(@D)/system/bluemsx/Machines/MSX2 - C-BIOS" \
		"$(@D)/system/bluemsx/Machines/MSX2+ - C-BIOS" $(TARGET_DIR)/usr/share/ember/free-bios/msx/Machines/
endef

$(eval $(generic-package))
