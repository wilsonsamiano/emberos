################################################################################
#
# libretro-dosbox-pure: DOSBox Pure: DOS games (zip files work as they are)
# Version: the branch until tools/pin-cores.sh pins it to a commit on the build machine.
#
################################################################################

LIBRETRO_DOSBOX_PURE_VERSION = main
LIBRETRO_DOSBOX_PURE_SITE = $(call github,schellingb,dosbox-pure,$(LIBRETRO_DOSBOX_PURE_VERSION))
LIBRETRO_DOSBOX_PURE_LICENSE = GPL-2.0

# Some cores keep their libretro build in Makefile.libretro, others in Makefile
define LIBRETRO_DOSBOX_PURE_BUILD_CMDS
	cd $(@D) && mf=Makefile; [ -f Makefile.libretro ] && mf=Makefile.libretro; \
	$(TARGET_MAKE_ENV) $(MAKE) -f $$mf platform=unix \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" LD="$(TARGET_CXX)"
endef

define LIBRETRO_DOSBOX_PURE_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D) -name 'dosbox_pure_libretro.so' | head -n 1) \
		$(TARGET_DIR)/usr/lib/libretro/dosbox_pure_libretro.so
endef

$(eval $(generic-package))
