################################################################################
#
# libretro-tyrquake: TyrQuake: Quake (id1/pak0.pak)
# Version: the branch until tools/pin-cores.sh pins it to a commit on the build machine.
#
################################################################################

LIBRETRO_TYRQUAKE_VERSION = master
LIBRETRO_TYRQUAKE_SITE = $(call github,libretro,tyrquake,$(LIBRETRO_TYRQUAKE_VERSION))
LIBRETRO_TYRQUAKE_LICENSE = GPL-2.0

# Some cores keep their libretro build in Makefile.libretro, others in Makefile
define LIBRETRO_TYRQUAKE_BUILD_CMDS
	cd $(@D) && mf=Makefile; [ -f Makefile.libretro ] && mf=Makefile.libretro; \
	$(TARGET_MAKE_ENV) $(MAKE) -f $$mf platform=unix \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" LD="$(TARGET_CC)"
endef

define LIBRETRO_TYRQUAKE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D) -name 'tyrquake_libretro.so' | head -n 1) \
		$(TARGET_DIR)/usr/lib/libretro/tyrquake_libretro.so
endef

$(eval $(generic-package))
