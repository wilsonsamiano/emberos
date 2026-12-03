################################################################################
#
# apotris: a block-stacking puzzle game, built in (shows under Ports)
#
# Upstream builds with meson and fetches some libraries through wrap files;
# Buildroot builds offline, so those come as extra downloads and go into
# meson's packagecache, where it looks before trying the network.
#
################################################################################

APOTRIS_VERSION = v4.2.0
APOTRIS_SITE = https://gitea.com/akouzoukos/apotris.git
APOTRIS_SITE_METHOD = git
APOTRIS_GIT_SUBMODULES = YES
APOTRIS_LICENSE = AGPL-3.0
APOTRIS_LICENSE_FILES = LICENSE.txt
APOTRIS_DEPENDENCIES = sdl2 sdl2_mixer opus libogg libcurl openssl zlib libgles json-for-modern-cpp host-pkgconf $(BR2_CMAKE_HOST_DEPENDENCY)

# the wrap files' sources, from meson's wrapdb mirror (same file names the
# wraps expect); JSON comes from Buildroot's json-for-modern-cpp instead
APOTRIS_WRAPDB = https://github.com/mesonbuild/wrapdb/releases/download
APOTRIS_EXTRA_DOWNLOADS = \
	$(APOTRIS_WRAPDB)/cpr_1.11.2-1/cpr-1.11.2.tar.gz \
	$(APOTRIS_WRAPDB)/cpr_1.11.2-1/cpr_1.11.2-1_patch.zip \
	$(APOTRIS_WRAPDB)/sergiusthebest-plog_1.1.10-1/1.1.10.tar.gz \
	$(APOTRIS_WRAPDB)/sergiusthebest-plog_1.1.10-1/sergiusthebest-plog_1.1.10-1_patch.zip
define APOTRIS_WRAP_CACHE
	mkdir -p $(@D)/subprojects/packagecache
	$(foreach f,$(notdir $(APOTRIS_EXTRA_DOWNLOADS)),cp $(APOTRIS_DL_DIR)/$(f) $(@D)/subprojects/packagecache/$(f)
	)
endef
APOTRIS_POST_EXTRACT_HOOKS += APOTRIS_WRAP_CACHE

APOTRIS_CONF_OPTS = -Dportmaster=true
# its own libraries (Tilengine, SoLoud, OpenMPT...) go into the program;
# Buildroot already passes --default-library=shared, so change it afterwards
define APOTRIS_STATIC_LIBS
	$(TARGET_MAKE_ENV) $(MESON) configure -Ddefault_library=static $(@D)/buildroot-build
endef
APOTRIS_POST_CONFIGURE_HOOKS += APOTRIS_STATIC_LIBS
# upstream's build calls "xxd -i"; a small stand-in saves needing vim
APOTRIS_CONF_ENV = PATH=$(APOTRIS_PKGDIR):$(BR_PATH)
APOTRIS_NINJA_ENV = PATH=$(APOTRIS_PKGDIR):$(BR_PATH)

# The game finds "assets/" and writes "Apotris.sav" in the folder it runs
# from: the launch script runs it from a folder on the games card.
define APOTRIS_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/buildroot-build/Apotris $(TARGET_DIR)/usr/bin/apotris
	rm -rf $(TARGET_DIR)/usr/share/apotris
	mkdir -p $(TARGET_DIR)/usr/share/apotris
	cp -r $(@D)/assets $(TARGET_DIR)/usr/share/apotris/assets
	rm -f $(TARGET_DIR)/usr/share/apotris/assets/meson.build $(TARGET_DIR)/usr/share/apotris/assets/shaders/meson.build
	cp -r $(@D)/license $(TARGET_DIR)/usr/share/apotris/license
	$(INSTALL) -m 0644 $(@D)/LICENSE.txt $(TARGET_DIR)/usr/share/apotris/LICENSE.txt
	$(INSTALL) -D -m 0755 $(APOTRIS_PKGDIR)/Apotris.sh $(TARGET_DIR)/usr/share/ember/ports/Apotris.sh
	$(INSTALL) -D -m 0644 $(APOTRIS_PKGDIR)/cover.png $(TARGET_DIR)/usr/share/ember/ports/images/Apotris-image.png
endef

$(eval $(meson-package))
