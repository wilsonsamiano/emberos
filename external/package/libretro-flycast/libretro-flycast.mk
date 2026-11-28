LIBRETRO_FLYCAST_VERSION = v2.7
LIBRETRO_FLYCAST_SITE = https://github.com/flyinghead/flycast.git
LIBRETRO_FLYCAST_SITE_METHOD = git
LIBRETRO_FLYCAST_GIT_SUBMODULES = YES
LIBRETRO_FLYCAST_LICENSE = GPL-2.0
LIBRETRO_FLYCAST_DEPENDENCIES = mesa3d zlib
LIBRETRO_FLYCAST_SUPPORTS_IN_SOURCE_BUILD = NO
LIBRETRO_FLYCAST_CONF_OPTS = -DLIBRETRO=ON -DUSE_GLES=ON -DUSE_VULKAN=OFF -DUSE_OPENMP=OFF \
	-DCMAKE_BUILD_TYPE=Release

define LIBRETRO_FLYCAST_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/buildroot-build/flycast_libretro.so $(TARGET_DIR)/usr/lib/libretro/flycast_libretro.so
	# libraries the core is linked against (built alongside it)
	cp -a $(@D)/buildroot-build/core/deps/nowide/nowide.so.* $(@D)/buildroot-build/core/deps/libzip/lib/zip.so.* \
		$(TARGET_DIR)/usr/lib/
endef

$(eval $(cmake-package))
