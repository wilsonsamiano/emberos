################################################################################
#
# libretro-prboom: PrBoom: Doom, Doom II, Final Doom and other WADs
# Version: the branch until tools/pin-cores.sh pins it to a commit on the build machine.
#
################################################################################

LIBRETRO_PRBOOM_VERSION = master
LIBRETRO_PRBOOM_SITE = $(call github,libretro,libretro-prboom,$(LIBRETRO_PRBOOM_VERSION))
LIBRETRO_PRBOOM_LICENSE = GPL-2.0

# Some cores keep their libretro build in Makefile.libretro, others in Makefile
define LIBRETRO_PRBOOM_BUILD_CMDS
	cd $(@D) && mf=Makefile; [ -f Makefile.libretro ] && mf=Makefile.libretro; \
	$(TARGET_MAKE_ENV) $(MAKE) -f $$mf platform=unix \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" LD="$(TARGET_CC)"
endef

define LIBRETRO_PRBOOM_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D) -name 'prboom_libretro.so' | head -n 1) \
		$(TARGET_DIR)/usr/lib/libretro/prboom_libretro.so
	# its own data file (menus, fonts), copied to the BIOS folder by ember-run
	$(INSTALL) -D -m 0644 $(@D)/prboom.wad $(TARGET_DIR)/usr/share/prboom/prboom.wad
endef

$(eval $(generic-package))
