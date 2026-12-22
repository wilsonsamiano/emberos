EMBER_LAUNCHER_VERSION = 1.0
EMBER_LAUNCHER_SITE = $(BR2_EXTERNAL_EMBEROS_PATH)/../launcher
EMBER_LAUNCHER_SITE_METHOD = local
EMBER_LAUNCHER_LICENSE = GPL-2.0+
EMBER_LAUNCHER_DEPENDENCIES = sdl2 sdl2_ttf sdl2_image libqrencode libglib2 host-pkgconf

EMBER_LAUNCHER_PROGRAMS = ember ember-hwd ember-web ember-flash ember-padd ember-logd ember-cec ember-players ember-scrape ember-romcheck ember-cheevos ember-glinfo ember-gamepadd

define EMBER_LAUNCHER_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) CC="$(TARGET_CC)" \
		CFLAGS="$(TARGET_CFLAGS)" LDFLAGS="$(TARGET_LDFLAGS)" \
		PKG_CONFIG="$(PKG_CONFIG_HOST_BINARY)" -B $(EMBER_LAUNCHER_PROGRAMS)
endef

define EMBER_LAUNCHER_INSTALL_TARGET_CMDS
	for p in $(EMBER_LAUNCHER_PROGRAMS); do \
		$(INSTALL) -D -m 0755 $(@D)/$$p $(TARGET_DIR)/usr/bin/$$p || exit 1; \
	done
	rm -rf $(TARGET_DIR)/usr/share/ember/web
	mkdir -p $(TARGET_DIR)/usr/share/ember/web
	$(INSTALL) -m 0644 $(@D)/web/* $(TARGET_DIR)/usr/share/ember/web/
	rm -rf $(TARGET_DIR)/usr/share/ember/icons
	mkdir -p $(TARGET_DIR)/usr/share/ember/icons
	$(INSTALL) -m 0644 $(@D)/icons/png/*.png $(TARGET_DIR)/usr/share/ember/icons/
	# Ember's own boxes for PortMaster and Ports library entries (boxes/)
	rm -rf $(TARGET_DIR)/usr/share/ember/boxes
	mkdir -p $(TARGET_DIR)/usr/share/ember/boxes
	$(INSTALL) -m 0644 $(@D)/boxes/*.png $(TARGET_DIR)/usr/share/ember/boxes/
	rm -rf $(TARGET_DIR)/usr/share/ember/themes
	mkdir -p $(TARGET_DIR)/usr/share/ember/themes
	cp -r $(@D)/themes/. $(TARGET_DIR)/usr/share/ember/themes/
	rm -rf $(TARGET_DIR)/usr/share/ember/radio
	mkdir -p $(TARGET_DIR)/usr/share/ember/radio
	cp -r $(@D)/radio/. $(TARGET_DIR)/usr/share/ember/radio/
	rm -rf $(TARGET_DIR)/usr/share/ember/fonts
	mkdir -p $(TARGET_DIR)/usr/share/ember/fonts
	for f in $(@D)/fonts/*; do case "$$f" in *DejaVu*) ;; *) $(INSTALL) -m 0644 "$$f" $(TARGET_DIR)/usr/share/ember/fonts/ ;; esac; done
	rm -rf $(TARGET_DIR)/usr/share/ember/sounds
	mkdir -p $(TARGET_DIR)/usr/share/ember/sounds
	$(INSTALL) -m 0644 $(@D)/sounds/*.wav $(TARGET_DIR)/usr/share/ember/sounds/
	mkdir -p $(TARGET_DIR)/usr/share/ember/lang
	$(INSTALL) -m 0644 $(@D)/lang/*.txt $(TARGET_DIR)/usr/share/ember/lang/
	rm -rf $(TARGET_DIR)/usr/share/ember/rumble
	mkdir -p $(TARGET_DIR)/usr/share/ember/rumble
	cp -r $(@D)/rumble/. $(TARGET_DIR)/usr/share/ember/rumble/
	# the music library's tags, read in the background (media.h)
	$(INSTALL) -D -m 0755 $(@D)/ember-music-tags $(TARGET_DIR)/usr/bin/ember-music-tags
	# the Ports library: decomp/recomp ports through PortMaster (ports.h)
	$(INSTALL) -D -m 0755 $(@D)/ember-ports $(TARGET_DIR)/usr/bin/ember-ports
	$(INSTALL) -D -m 0644 $(@D)/ports.cfg $(TARGET_DIR)/usr/share/ember/ports.cfg
	rm -rf $(TARGET_DIR)/usr/share/ember/ports-get
	mkdir -p $(TARGET_DIR)/usr/share/ember/ports-get
	$(INSTALL) -m 0644 $(@D)/ports-get/*.eport $(TARGET_DIR)/usr/share/ember/ports-get/
	# Ember's changes to some ports (ember-ports handheld-patch)
	rm -rf $(TARGET_DIR)/usr/share/ember/port-patches
	mkdir -p $(TARGET_DIR)/usr/share/ember/port-patches
	$(INSTALL) -m 0644 $(@D)/port-patches/*.patch $(TARGET_DIR)/usr/share/ember/port-patches/
	# Get themes & games (get.h): ember-get and the catalog it starts from
	$(INSTALL) -D -m 0755 $(@D)/ember-get $(TARGET_DIR)/usr/bin/ember-get
	$(INSTALL) -D -m 0644 $(EMBER_LAUNCHER_SITE)/../content/content.cfg $(TARGET_DIR)/usr/share/ember/content.cfg
endef

$(eval $(generic-package))
