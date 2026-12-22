CC      ?= gcc
PKG_CONFIG ?= pkg-config
CFLAGS  ?= -O2
WARN    = -std=gnu11 -Wall -Wextra -Wno-format-truncation
EMBER_CFLAGS = $(WARN) $(shell $(PKG_CONFIG) --cflags sdl2 SDL2_ttf SDL2_image)
EMBER_LIBS   = $(shell $(PKG_CONFIG) --libs sdl2 SDL2_ttf SDL2_image) -lm
# QR codes (the companion app's address): with libqrencode when it is there
ifneq ($(shell $(PKG_CONFIG) --exists libqrencode && echo y),)
EMBER_CFLAGS += -DHAVE_QRENCODE $(shell $(PKG_CONFIG) --cflags libqrencode)
EMBER_LIBS   += $(shell $(PKG_CONFIG) --libs libqrencode)
endif

all: ember ember-hwd ember-web ember-flash ember-padd ember-logd ember-cec ember-players ember-scrape ember-romcheck ember-cheevos ember-glinfo ember-gamepadd

ember: src/main.c src/bezels.h src/check.h src/cuefix.h src/cheevos.h src/bios.h src/hashes.h src/cores.h src/cloud.h src/quickmenu.h src/manual.h src/profiles.h src/kidgames.h src/lights.h src/daily.h src/stats.h src/uisound.h src/devcare.h src/netextra.h src/padlink.h src/library.h src/media.h src/views.h src/picload.h src/shelves.h src/myshelf.h src/tate.h src/textstyle.h src/qmrows.h src/tips.h src/platform.h src/platform-posix.h src/send.h src/steamport.h
	$(CC) $(EMBER_CFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< $(EMBER_LIBS) $(LDLIBS)

# the launcher as an app for this Linux computer (the top folder's
# "make launcher" builds and runs it)
ember-desktop: src/main.c src/bezels.h src/check.h src/cuefix.h src/cheevos.h src/bios.h src/hashes.h src/cores.h src/cloud.h src/quickmenu.h src/manual.h src/profiles.h src/kidgames.h src/lights.h src/daily.h src/stats.h src/uisound.h src/devcare.h src/netextra.h src/padlink.h src/library.h src/media.h src/views.h src/picload.h src/shelves.h src/myshelf.h src/desktop.h src/emus.h src/heroic.h src/platform.h src/platform-posix.h src/send.h src/steamport.h
	$(CC) $(EMBER_CFLAGS) $(CFLAGS) -DEMBER_DESKTOP -DEMBER_VERSION='"$(or $(VERSION),development)"' $(LDFLAGS) -o $@ src/main.c $(EMBER_LIBS) $(LDLIBS)

# the launcher for Windows, cross-built with MinGW-w64 on Linux (or MSYS2):
#   windows/get-sdl.sh && make ember.exe
# NOT RUN ON WINDOWS YET (see src/platform-win32.h). Beside it it needs
# SDL2.dll, SDL2_ttf.dll and SDL2_image.dll (WIN_SDL/bin) and share/ember.
WIN_CC      ?= x86_64-w64-mingw32-gcc
WIN_WINDRES ?= x86_64-w64-mingw32-windres
WIN_SDL     ?= windows/sdl
WIN_CFLAGS  = $(WARN) -O2 -D_WIN32_WINNT=0x0A00 -I$(WIN_SDL)/include/SDL2 -I$(WIN_SDL)/include -DEMBER_DESKTOP -DEMBER_VERSION='"$(or $(VERSION),development)"'
WIN_LIBS    = -L$(WIN_SDL)/lib -lmingw32 -lSDL2main -lSDL2_ttf -lSDL2_image -lSDL2 -mwindows -lws2_32 -lshell32 \
              -static-libgcc -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic -lm
ember.exe: src/main.c src/bezels.h src/check.h src/bios.h src/hashes.h src/profiles.h src/kidgames.h src/lights.h src/daily.h src/stats.h src/uisound.h src/devcare.h src/netextra.h src/padlink.h src/library.h src/desktop.h src/emus.h src/platform.h src/platform-win32.h src/send.h src/steamport.h windows/ember.rc windows/ember.manifest
	cd windows && $(WIN_WINDRES) ember.rc -O coff -o ../ember-res.o
	$(WIN_CC) $(WIN_CFLAGS) -o $@ src/main.c ember-res.o $(WIN_LIBS)
	rm -f ember-res.o

# the helpers it starts (player counts, box art)
ember-players.exe: src/players.c
	$(WIN_CC) $(WARN) -O2 -o $@ $< -static-libgcc
ember-scrape.exe: src/scrape.c
	$(WIN_CC) $(WARN) -O2 -o $@ $< -static-libgcc
ember-romcheck.exe: src/romcheck.c src/hashes.h
	$(WIN_CC) $(WARN) -O2 -o $@ $< -static-libgcc

# a folder to unzip anywhere and run (Ember/bin/ember.exe), and its zip:
#   make windows-zip   ->  Ember-windows-x64.zip   (UNTESTED ON WINDOWS)
WIN_OUT ?= dist-windows/Ember
windows-dir: ember.exe ember-players.exe ember-scrape.exe ember-romcheck.exe
	rm -rf $(WIN_OUT)
	@# (as install-desktop, less the Linux programs and scripts)
	install -d $(addprefix $(WIN_OUT)/share/ember/,icons/hd lang sounds themes rumble fonts bin boxes ports-get-pc) $(WIN_OUT)/bin $(WIN_OUT)/lib/ember/cores
	install -m644 icons/png/*.png $(WIN_OUT)/share/ember/icons/
	install -m644 icons/png-hd/*.png $(WIN_OUT)/share/ember/icons/hd/
	install -m644 lang/*.txt $(WIN_OUT)/share/ember/lang/
	install -m644 sounds/*.wav $(WIN_OUT)/share/ember/sounds/
	cp -r themes/. $(WIN_OUT)/share/ember/themes/
	cp -r rumble/. $(WIN_OUT)/share/ember/rumble/
	install -m644 fonts/* $(WIN_OUT)/share/ember/fonts/
	install -m644 ports.cfg $(WIN_OUT)/share/ember/
	install -m644 ports-get-pc/*.eport $(WIN_OUT)/share/ember/ports-get-pc/
	install -m644 boxes/*.png $(WIN_OUT)/share/ember/boxes/
	cat $(OVL)/etc/ember/systems.cfg systems-desktop.cfg > $(WIN_OUT)/share/ember/systems.cfg
	install -m644 emulators.cfg $(WIN_OUT)/share/ember/
	install -m644 ember.exe ember-players.exe ember-scrape.exe ember-romcheck.exe $(WIN_SDL)/bin/SDL2.dll $(WIN_SDL)/bin/SDL2_ttf.dll $(WIN_SDL)/bin/SDL2_image.dll $(WIN_OUT)/bin/
	install -m644 windows/README.txt $(WIN_OUT)/
windows-zip: windows-dir
	rm -f Ember-windows-x64.zip
	cd $(dir $(WIN_OUT)) && zip -qr $(CURDIR)/Ember-windows-x64.zip $(notdir $(WIN_OUT))

# install DESTDIR/PREFIX (the app and what it needs, without the games)
PREFIX ?= /usr/local
OVL     = ../external/board/rg34xx/rootfs-overlay
install-desktop: ember-desktop ember-players ember-scrape ember-romcheck ember-cheevos
	install -Dm755 ember-desktop $(DESTDIR)$(PREFIX)/bin/ember
	install -Dm755 ember-players $(DESTDIR)$(PREFIX)/bin/ember-players
	install -Dm755 ember-scrape $(DESTDIR)$(PREFIX)/bin/ember-scrape
	install -d $(addprefix $(DESTDIR)$(PREFIX)/share/ember/,icons lang sounds themes rumble bin)
	install -m644 icons/png/*.png $(DESTDIR)$(PREFIX)/share/ember/icons/
	install -d $(DESTDIR)$(PREFIX)/share/ember/icons/hd
	install -m644 icons/png-hd/*.png $(DESTDIR)$(PREFIX)/share/ember/icons/hd/
	install -d $(DESTDIR)$(PREFIX)/share/ember/boxes
	install -m644 boxes/*.png $(DESTDIR)$(PREFIX)/share/ember/boxes/
	install -m644 lang/*.txt $(DESTDIR)$(PREFIX)/share/ember/lang/
	install -m644 sounds/*.wav $(DESTDIR)$(PREFIX)/share/ember/sounds/
	cp -r themes/. $(DESTDIR)$(PREFIX)/share/ember/themes/
	cp -r rumble/. $(DESTDIR)$(PREFIX)/share/ember/rumble/
	install -d $(DESTDIR)$(PREFIX)/share/ember/radio
	cp -r radio/. $(DESTDIR)$(PREFIX)/share/ember/radio/
	install -d $(DESTDIR)$(PREFIX)/share/ember/fonts
	install -m644 fonts/* $(DESTDIR)$(PREFIX)/share/ember/fonts/
	# the music library's tags (media.h, ember-music-tags)
	install -m755 ember-music-tags $(DESTDIR)$(PREFIX)/share/ember/bin/
	# the Ports library (ports.h, ember-ports)
	install -m755 ember-ports $(DESTDIR)$(PREFIX)/share/ember/bin/
	install -m644 ports.cfg $(DESTDIR)$(PREFIX)/share/ember/
	# the player's Steam games that a handheld can run (steamport.h, ember-steamports)
	install -m755 ember-steamports $(DESTDIR)$(PREFIX)/share/ember/bin/
	install -m644 steam-ports.cfg $(DESTDIR)$(PREFIX)/share/ember/
	install -d $(DESTDIR)$(PREFIX)/share/ember/ports-get-pc
	install -m644 ports-get-pc/*.eport $(DESTDIR)$(PREFIX)/share/ember/ports-get-pc/
	# Get themes & games (get.h, ember-get)
	install -m755 ember-get $(DESTDIR)$(PREFIX)/share/ember/bin/
	install -m644 ../content/content.cfg $(DESTDIR)$(PREFIX)/share/ember/
	cat $(OVL)/etc/ember/systems.cfg systems-desktop.cfg > $(DESTDIR)$(PREFIX)/share/ember/systems.cfg
	install -m644 emulators.cfg $(DESTDIR)$(PREFIX)/share/ember/
	install -m755 ember-players $(DESTDIR)$(PREFIX)/share/ember/bin/
	install -m755 ember-scrape $(DESTDIR)$(PREFIX)/share/ember/bin/
	install -m755 ember-romcheck $(DESTDIR)$(PREFIX)/share/ember/bin/
	install -m755 ember-cheevos $(DESTDIR)$(PREFIX)/share/ember/bin/
	install -m755 ember-steam-shortcut $(DESTDIR)$(PREFIX)/bin/
	install -d $(DESTDIR)$(PREFIX)/share/ember/steam
	install -m644 steam/*.png $(DESTDIR)$(PREFIX)/share/ember/steam/
	for p in ember-media ember-netplay ember-ss ember-manual; do install -m755 $(OVL)/usr/bin/$$p $(DESTDIR)$(PREFIX)/share/ember/bin/ || exit 1; done
	@# ScreenScraper developer ID: from SCREENSCRAPER_DEVID/SCREENSCRAPER_DEVPASSWORD
	@# (CI secrets of the same names) or the untracked file ../screenscraper-dev
	@sh ../tools/ss-devid.sh $(DESTDIR)$(PREFIX)/share/ember/screenscraper-dev
	install -Dm644 icons/png/brand-mark.png $(DESTDIR)$(PREFIX)/share/pixmaps/ember.png
	install -Dm644 ember.desktop $(DESTDIR)$(PREFIX)/share/applications/ember.desktop

ember-hwd: src/hwd.c
	$(CC) $(WARN) $(CFLAGS) $(LDFLAGS) -o $@ $<

ember-padd: src/padd.c
	$(CC) $(WARN) $(CFLAGS) $(LDFLAGS) -o $@ $<

# the handheld as a controller for a computer (ember-gamepad): over USB, and
# with GIO over Bluetooth too
ifneq ($(shell $(PKG_CONFIG) --exists gio-unix-2.0 && echo y),)
GAMEPAD_CFLAGS = -DHAVE_GIO $(shell $(PKG_CONFIG) --cflags gio-unix-2.0)
GAMEPAD_LIBS   = $(shell $(PKG_CONFIG) --libs gio-unix-2.0)
endif
ember-gamepadd: src/gamepad.c
	$(CC) $(WARN) $(GAMEPAD_CFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< $(GAMEPAD_LIBS) -lpthread

ember-cec: src/cec.c
	$(CC) $(WARN) $(CFLAGS) $(LDFLAGS) -o $@ $<

ember-logd: src/logd.c
	$(CC) $(WARN) $(CFLAGS) $(LDFLAGS) -o $@ $<

ember-web: src/web.c
	$(CC) $(WARN) $(CFLAGS) $(LDFLAGS) -o $@ $<

# static: runs from RAM while the rootfs is overwritten
ember-flash: src/flash.c
	$(CC) $(WARN) $(CFLAGS) $(LDFLAGS) -static -o $@ $<

ember-players: src/players.c
	$(CC) $(WARN) $(CFLAGS) $(LDFLAGS) -o $@ $<

# what OpenGL ES and SDL2 a port gets (ember-portmaster info); libEGL and
# libGLESv2 are opened at run time, so no GL headers or libraries to build it
ember-glinfo: src/glinfo.c
	$(CC) $(WARN) $(CFLAGS) $(LDFLAGS) -o $@ $< -ldl

ember-scrape: src/scrape.c
	$(CC) $(WARN) $(CFLAGS) $(LDFLAGS) -o $@ $<
# checks games against the No-Intro lists, in the background (check.h)
ember-romcheck: src/romcheck.c src/hashes.h
	$(CC) $(WARN) $(CFLAGS) $(LDFLAGS) -o $@ $<
# a game's RetroAchievements list for the Achievements page (cheevos.h), with
# rcheevos (src/rcheevos, MIT) to identify games the way RetroArch does
RC_DIR  = src/rcheevos
RC_SRCS = $(RC_DIR)/src/api/rc_api_common.c $(RC_DIR)/src/api/rc_api_runtime.c $(RC_DIR)/src/api/rc_api_user.c \
          $(wildcard $(RC_DIR)/src/hash/*.c) $(wildcard $(RC_DIR)/src/util/*.c) $(wildcard $(RC_DIR)/src/runtime/*.c)
ember-cheevos: src/cheevos.c $(RC_SRCS)
	$(CC) -std=gnu11 $(CFLAGS) -I$(RC_DIR)/include -I$(RC_DIR)/src $(LDFLAGS) -o $@ src/cheevos.c $(RC_SRCS) -lm

clean:
	rm -rf dist-windows Ember-windows-x64.zip ember-players.exe ember-scrape.exe ember-romcheck.exe
	rm -f ember.exe ember ember-desktop ember-hwd ember-web ember-flash ember-padd ember-logd ember-cec ember-players ember-scrape ember-romcheck ember-cheevos ember-glinfo ember-gamepadd

.PHONY: all clean install-desktop

# system pictures: SVGs drawn by icons/gen.py, PNGs committed (needs rsvg-convert)
icons:
	cd icons && python3 -I gen.py svg
	mkdir -p icons/png
	for f in icons/svg/*.svg; do rsvg-convert -w 112 -h 112 $$f -o icons/png/$$(basename $$f .svg).png; done
	mkdir -p icons/png-hd                    # for big screens (the desktop app at up to 4K)
	for f in icons/svg/*.svg; do rsvg-convert -w 480 -h 480 $$f -o icons/png-hd/$$(basename $$f .svg).png; done

.PHONY: icons
