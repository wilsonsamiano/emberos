RETROARCH_VERSION = 1.22.2
RETROARCH_SITE = $(call github,libretro,RetroArch,v$(RETROARCH_VERSION))
RETROARCH_LICENSE = GPL-3.0+
RETROARCH_LICENSE_FILES = COPYING
RETROARCH_DEPENDENCIES = host-pkgconf alsa-lib libdrm mesa3d zlib freetype udev

RETROARCH_CONF_OPTS = \
	--prefix=/usr \
	--disable-x11 --disable-wayland --disable-xvideo --disable-xrandr \
	--enable-kms --enable-egl --enable-opengles --enable-opengles3 \
	--disable-opengl1 --disable-opengl_core --disable-vulkan \
	--enable-alsa --disable-pulse --disable-jack --disable-oss --disable-sdl --disable-sdl2 \
	--enable-udev --enable-threads --enable-zlib --enable-freetype \
	--disable-qt --disable-ffmpeg --disable-discord --disable-v4l2 \
	--disable-videocore --disable-mali_fbdev --disable-builtinbearssl \
	--enable-rgui --disable-materialui --enable-ozone --disable-xmb

define RETROARCH_CONFIGURE_CMDS
	(cd $(@D) && rm -f config.cache && \
		$(TARGET_CONFIGURE_OPTS) \
		CROSS_COMPILE="$(TARGET_CROSS)" \
		PKG_CONF_PATH="$(PKG_CONFIG_HOST_BINARY)" \
		./configure $(RETROARCH_CONF_OPTS))
endef

define RETROARCH_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) \
		CC="$(TARGET_CC)" CXX="$(TARGET_CXX)" LD="$(TARGET_CXX)"
endef

define RETROARCH_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/retroarch $(TARGET_DIR)/usr/bin/retroarch
endef

$(eval $(generic-package))
