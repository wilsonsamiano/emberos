################################################################################
#
# libretro-gearcoleco: Gearcoleco: ColecoVision (needs colecovision.rom)
# Version: the branch until tools/pin-cores.sh pins it to a commit on the build machine.
#
################################################################################

LIBRETRO_GEARCOLECO_VERSION = master
LIBRETRO_GEARCOLECO_SITE = $(call github,drhelius,Gearcoleco,$(LIBRETRO_GEARCOLECO_VERSION))
LIBRETRO_GEARCOLECO_LICENSE = GPL-3.0

# Some cores keep their libretro build in Makefile.libretro, others in Makefile
define LIBRETRO_GEARCOLECO_BUILD_CMDS
	cd $(@D)/platforms/libretro && mf=Makefile; [ -f Makefile.libretro ] && mf=Makefile.libretro; \
	$(TARGET_MAKE_ENV) $(MAKE) -f $$mf platform=unix \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" LD="$(TARGET_CXX)"
endef

define LIBRETRO_GEARCOLECO_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D) -name 'gearcoleco_libretro.so' | head -n 1) \
		$(TARGET_DIR)/usr/lib/libretro/gearcoleco_libretro.so
endef

$(eval $(generic-package))
