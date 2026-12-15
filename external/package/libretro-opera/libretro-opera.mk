################################################################################
#
# libretro-opera: Opera: 3DO (needs panafz10.bin or another 3DO BIOS)
# Version: the branch until tools/pin-cores.sh pins it to a commit on the build machine.
#
################################################################################

LIBRETRO_OPERA_VERSION = master
LIBRETRO_OPERA_SITE = $(call github,libretro,opera-libretro,$(LIBRETRO_OPERA_VERSION))
LIBRETRO_OPERA_LICENSE = LGPL-2.1

# Some cores keep their libretro build in Makefile.libretro, others in Makefile
define LIBRETRO_OPERA_BUILD_CMDS
	cd $(@D) && mf=Makefile; [ -f Makefile.libretro ] && mf=Makefile.libretro; \
	$(TARGET_MAKE_ENV) $(MAKE) -f $$mf platform=unix \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" LD="$(TARGET_CC)"
endef

define LIBRETRO_OPERA_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D) -name 'opera_libretro.so' | head -n 1) \
		$(TARGET_DIR)/usr/lib/libretro/opera_libretro.so
endef

$(eval $(generic-package))
