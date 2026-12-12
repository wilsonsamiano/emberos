# Ember Flasher: writes Ember OS images to microSD cards and USB drives.
#   make              build ember-flasher for this computer (Linux for now)
#   make gui          also build ember-flasher-gui, the window app (needs SDL2, SDL2_ttf, SDL2_image)
#   make test         write test images to loop devices and check them (needs root)
#   make install      PREFIX=/usr/local, DESTDIR for packaging
CC         ?= gcc
PKG_CONFIG ?= pkg-config
CFLAGS     ?= -O2
VERSION    ?= $(shell git describe --tags --always --dirty 2>/dev/null || echo development)
WARN        = -std=gnu11 -Wall -Wextra -Wno-format-truncation
DEFS        = -DEF_VERSION='"$(VERSION)"' -D_FORTIFY_SOURCE=2
LIBS        = $(shell $(PKG_CONFIG) --libs liblzma zlib 2>/dev/null || echo -llzma -lz)
INCS        = $(shell $(PKG_CONFIG) --cflags liblzma zlib 2>/dev/null)

# shared by every operating system; the platform file is the only part that differs
CORE     = src/main.c src/flash.c src/image.c src/sha256.c src/sums.c src/fetch.c
PLATFORM = src/linux/platform-linux.c
HDRS     = $(wildcard src/*.h)

# the window app: the same core, plus SDL for the window
GUI_SRC  = src/gui/app.c src/gui/draw.c src/gui/job.c
GUI_CORE = src/image.c src/sha256.c src/sums.c src/fetch.c $(PLATFORM)
GUI_HDRS = $(HDRS) $(wildcard src/gui/*.h)
SDL_CFLAGS = $(shell $(PKG_CONFIG) --cflags sdl2 SDL2_ttf SDL2_image)
SDL_LIBS   = $(shell $(PKG_CONFIG) --libs sdl2 SDL2_ttf SDL2_image) -lm

PREFIX ?= /usr/local

all: ember-flasher

ember-flasher: $(CORE) $(PLATFORM) $(HDRS)
	$(CC) $(WARN) $(DEFS) $(INCS) $(CFLAGS) $(LDFLAGS) -o $@ $(CORE) $(PLATFORM) $(LIBS) $(LDLIBS)

gui: ember-flasher ember-flasher-gui

ember-flasher-gui: $(GUI_SRC) $(GUI_CORE) $(GUI_HDRS)
	$(CC) $(WARN) $(DEFS) $(INCS) $(SDL_CFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $(GUI_SRC) $(GUI_CORE) $(LIBS) $(SDL_LIBS) $(LDLIBS)

sha256-test: tests/sha256-test.c src/sha256.c src/sha256.h
	$(CC) $(WARN) $(CFLAGS) -o $@ tests/sha256-test.c src/sha256.c

test: ember-flasher sha256-test
	./sha256-test
	sh tests/loop-test.sh ./ember-flasher

install: ember-flasher
	install -Dm755 ember-flasher $(DESTDIR)$(PREFIX)/bin/ember-flasher
	install -d $(DESTDIR)/usr/share/polkit-1/actions
	sed 's|@BINDIR@|$(PREFIX)/bin|' data/org.emberos.flasher.policy.in > $(DESTDIR)/usr/share/polkit-1/actions/org.emberos.flasher.policy

# the window app, its font and icon, and a menu entry
install-gui: install ember-flasher-gui
	install -Dm755 ember-flasher-gui $(DESTDIR)$(PREFIX)/bin/ember-flasher-gui
	install -Dm644 ../launcher/fonts/DejaVuSans-Bold.ttf $(DESTDIR)$(PREFIX)/share/ember-flasher/DejaVuSans-Bold.ttf
	install -Dm644 ../branding/png/ember-os-mark-512.png $(DESTDIR)$(PREFIX)/share/ember-flasher/ember-os-mark.png
	install -Dm644 ../branding/png/ember-os-icon-512.png $(DESTDIR)$(PREFIX)/share/icons/hicolor/512x512/apps/ember-flasher.png
	install -d $(DESTDIR)$(PREFIX)/share/applications
	sed 's|@BINDIR@|$(PREFIX)/bin|' data/ember-flasher.desktop.in > $(DESTDIR)$(PREFIX)/share/applications/ember-flasher.desktop

clean:
	rm -f ember-flasher ember-flasher-gui sha256-test

.PHONY: all gui test install install-gui clean
