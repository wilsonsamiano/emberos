################################################################################
#
# libretro-fake08: FAKE-08: PICO-8 games (.p8, .p8.png)
# Version: the branch until tools/pin-cores.sh pins it to a commit on the build machine.
#
################################################################################

LIBRETRO_FAKE08_VERSION = master
LIBRETRO_FAKE08_SITE = $(call github,jtothebell,fake-08,$(LIBRETRO_FAKE08_VERSION))
LIBRETRO_FAKE08_LICENSE = MIT

# Some cores keep their libretro build in Makefile.libretro, others in Makefile
define LIBRETRO_FAKE08_BUILD_CMDS
	cd $(@D)/platform/libretro && mf=Makefile; [ -f Makefile.libretro ] && mf=Makefile.libretro; \
	$(TARGET_MAKE_ENV) $(MAKE) -f $$mf platform=unix \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" LD="$(TARGET_CXX)"
endef

define LIBRETRO_FAKE08_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D) -name 'fake08_libretro.so' | head -n 1) \
		$(TARGET_DIR)/usr/lib/libretro/fake08_libretro.so
endef

$(eval $(generic-package))
