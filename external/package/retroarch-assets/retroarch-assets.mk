# RetroArch's menu fonts and icons (only the Ozone menu's; the whole
# retroarch-assets repository is about 1 GB). Fetched with a sparse git clone
# and kept as a small tarball in the download folder.
RETROARCH_ASSETS_VERSION = 8c918e2872482139273374ef4cc6c7aff34d7585
RETROARCH_ASSETS_SOURCE =
RETROARCH_ASSETS_LICENSE = CC-BY-4.0
RETROARCH_ASSETS_DIRS = ozone
RETROARCH_ASSETS_TARBALL = $(BR2_DL_DIR)/retroarch-assets/retroarch-assets-ozone-$(RETROARCH_ASSETS_VERSION).tar.gz

define RETROARCH_ASSETS_EXTRACT_CMDS
	if [ ! -f $(RETROARCH_ASSETS_TARBALL) ]; then \
		rm -rf $(@D)/git && \
		git clone -q --filter=blob:none --no-checkout https://github.com/libretro/retroarch-assets.git $(@D)/git && \
		git -C $(@D)/git sparse-checkout set --no-cone $(addprefix /,$(RETROARCH_ASSETS_DIRS)) && \
		git -C $(@D)/git checkout -q $(RETROARCH_ASSETS_VERSION) && \
		mkdir -p $(dir $(RETROARCH_ASSETS_TARBALL)) && \
		tar -C $(@D)/git -czf $(RETROARCH_ASSETS_TARBALL) $(RETROARCH_ASSETS_DIRS) && \
		rm -rf $(@D)/git; \
	fi
	tar -C $(@D) -xzf $(RETROARCH_ASSETS_TARBALL)
endef

define RETROARCH_ASSETS_INSTALL_TARGET_CMDS
	rm -rf $(TARGET_DIR)/usr/share/retroarch/assets
	mkdir -p $(TARGET_DIR)/usr/share/retroarch/assets
	cp -r $(addprefix $(@D)/,$(RETROARCH_ASSETS_DIRS)) $(TARGET_DIR)/usr/share/retroarch/assets/
endef

$(eval $(generic-package))
