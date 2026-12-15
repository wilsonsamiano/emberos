################################################################################
#
# libretro-vecx: vecx: GCE Vectrex
# Version: the branch until tools/pin-cores.sh pins it to a commit on the build machine.
#
################################################################################

LIBRETRO_VECX_VERSION = master
LIBRETRO_VECX_SITE = $(call github,libretro,libretro-vecx,$(LIBRETRO_VECX_VERSION))
LIBRETRO_VECX_LICENSE = GPL-3.0

# Some cores keep their libretro build in Makefile.libretro, others in Makefile
define LIBRETRO_VECX_BUILD_CMDS
	cd $(@D) && mf=Makefile; [ -f Makefile.libretro ] && mf=Makefile.libretro; \
	$(TARGET_MAKE_ENV) $(MAKE) -f $$mf platform=unix HAS_GPU=0 \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" AR="$(TARGET_AR)" LD="$(TARGET_CC)"
endef

define LIBRETRO_VECX_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $$(find $(@D) -name 'vecx_libretro.so' | head -n 1) \
		$(TARGET_DIR)/usr/lib/libretro/vecx_libretro.so
endef

$(eval $(generic-package))
