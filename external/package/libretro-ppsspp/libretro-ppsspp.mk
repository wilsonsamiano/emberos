LIBRETRO_PPSSPP_VERSION = v1.20.4
LIBRETRO_PPSSPP_SITE = https://github.com/hrydgard/ppsspp.git
LIBRETRO_PPSSPP_SITE_METHOD = git
LIBRETRO_PPSSPP_GIT_SUBMODULES = YES
LIBRETRO_PPSSPP_LICENSE = GPL-2.0+
LIBRETRO_PPSSPP_DEPENDENCIES = mesa3d zlib libpng
LIBRETRO_PPSSPP_SUPPORTS_IN_SOURCE_BUILD = NO
LIBRETRO_PPSSPP_CONF_OPTS = -DLIBRETRO=ON -DUSING_GLES2=ON -DUSING_EGL=OFF -DUSING_X11_VULKAN=OFF \
	-DUSE_WAYLAND_WSI=OFF -DUSE_DISCORD=OFF -DUSE_MINIUPNPC=OFF -DUSE_FFMPEG=ON -DUSE_SYSTEM_FFMPEG=OFF \
	-DHEADLESS=OFF -DUNITTEST=OFF -DSIMULATOR=OFF -DCMAKE_BUILD_TYPE=Release -DVULKAN=OFF

# the core wants its fonts and shaders in system/PPSSPP; ember-run copies them
# onto the card the first time a PSP game starts
define LIBRETRO_PPSSPP_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/buildroot-build/lib/ppsspp_libretro.so $(TARGET_DIR)/usr/lib/libretro/ppsspp_libretro.so
	# libraries the core is linked against (built alongside it)
	cp -a $(@D)/buildroot-build/lib/libcpu_features.so $(@D)/buildroot-build/lib/libglslang.so.12* \
		$(@D)/buildroot-build/lib/libSPIRV.so.12* $(TARGET_DIR)/usr/lib/
	rm -rf $(TARGET_DIR)/usr/share/ppsspp
	mkdir -p $(TARGET_DIR)/usr/share/ppsspp
	cp -r $(@D)/assets/. $(TARGET_DIR)/usr/share/ppsspp/
endef

$(eval $(cmake-package))
