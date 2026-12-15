################################################################################
#
# libretro-vice: VICE x64: Commodore 64
# Version: the branch until tools/pin-cores.sh pins it to a commit on the build machine.
#
################################################################################

LIBRETRO_VICE_VERSION = master
LIBRETRO_VICE_SITE = $(call github,libretro,vice-libretro,$(LIBRETRO_VICE_VERSION))
LIBRETRO_VICE_LICENSE = GPL-2.0

# Some cores keep their libretro build in Makefile.libretro, others in Makefile
define LIBRETRO_VICE_BUILD_CMDS
	cd $(@D) && mf=Makefile; [ -f Makefile.libretro ] && mf=Makefile.libretro; \
	$(TARGET_MAKE_ENV) $(MAKE) -f $$mf platform=unix EMUTYPE=x64 \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" LD="$(TARGET_CC)"
endef

define LIBRETRO_VICE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D) -name 'vice_x64_libretro.so' | head -n 1) \
		$(TARGET_DIR)/usr/lib/libretro/vice_x64_libretro.so
endef

$(eval $(generic-package))
