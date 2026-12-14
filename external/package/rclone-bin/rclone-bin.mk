# rclone's own static arm64 build (Settings > Saves > Cloud saves, cloud.h)
RCLONE_BIN_VERSION = 1.76.0
RCLONE_BIN_SOURCE = rclone-v$(RCLONE_BIN_VERSION)-linux-arm64.zip
RCLONE_BIN_SITE = https://github.com/rclone/rclone/releases/download/v$(RCLONE_BIN_VERSION)
RCLONE_BIN_LICENSE = MIT
RCLONE_BIN_LICENSE_FILES = README.txt

define RCLONE_BIN_EXTRACT_CMDS
	$(UNZIP) -o -d $(@D) $(RCLONE_BIN_DL_DIR)/$(RCLONE_BIN_SOURCE)
	mv $(@D)/rclone-v$(RCLONE_BIN_VERSION)-linux-arm64/* $(@D)/
endef

define RCLONE_BIN_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/rclone $(TARGET_DIR)/usr/bin/rclone
endef

$(eval $(generic-package))
