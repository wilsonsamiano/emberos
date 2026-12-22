################################################################################
#
# libretro-gw: Game & Watch (.mgw files)
# Version: pinned by hand (git with submodules, which GitHub tarballs leave out;
# tools/pin-cores.sh only pins $(call github,...) packages).
#
################################################################################

LIBRETRO_GW_VERSION = 864cffd1
LIBRETRO_GW_SITE = https://github.com/libretro/gw-libretro.git
LIBRETRO_GW_SITE_METHOD = git
LIBRETRO_GW_GIT_SUBMODULES = YES
LIBRETRO_GW_LICENSE = Zlib

# Some cores keep their libretro build in Makefile.libretro, others in Makefile
define LIBRETRO_GW_BUILD_CMDS
	cd $(@D) && mf=Makefile; [ -f Makefile.libretro ] && mf=Makefile.libretro; \
	$(TARGET_MAKE_ENV) $(MAKE) -f $$mf platform=unix \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" LD="$(TARGET_CC)"
endef

define LIBRETRO_GW_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D) -name 'gw_libretro.so' | head -n 1) \
		$(TARGET_DIR)/usr/lib/libretro/gw_libretro.so
endef

$(eval $(generic-package))
