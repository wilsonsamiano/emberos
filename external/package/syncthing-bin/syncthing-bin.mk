# Syncthing's own static arm64 build (Settings > Save sync)
SYNCTHING_BIN_VERSION = 2.1.7
SYNCTHING_BIN_SOURCE = syncthing-linux-arm64-v$(SYNCTHING_BIN_VERSION).tar.gz
SYNCTHING_BIN_SITE = https://github.com/syncthing/syncthing/releases/download/v$(SYNCTHING_BIN_VERSION)
SYNCTHING_BIN_LICENSE = MPL-2.0
SYNCTHING_BIN_LICENSE_FILES = LICENSE.txt

define SYNCTHING_BIN_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/syncthing $(TARGET_DIR)/usr/bin/syncthing
endef

$(eval $(generic-package))
