RETROARCH_SHADERS_VERSION = a35069864b4bf30f8c8e740d57206543fb7e745e
RETROARCH_SHADERS_SITE = $(call github,libretro,glsl-shaders,$(RETROARCH_SHADERS_VERSION))
RETROARCH_SHADERS_LICENSE = various (see each shader)

# the shader families behind Settings > Screen filter (GLES-friendly ones)
RETROARCH_SHADERS_DIRS = crt handheld interpolation scanlines

define RETROARCH_SHADERS_INSTALL_TARGET_CMDS
	rm -rf $(TARGET_DIR)/usr/share/retroarch/shaders
	mkdir -p $(TARGET_DIR)/usr/share/retroarch/shaders
	for d in $(RETROARCH_SHADERS_DIRS); do cp -r $(@D)/$$d $(TARGET_DIR)/usr/share/retroarch/shaders/ || exit 1; done
endef

$(eval $(generic-package))
