# Ember Flasher: writes Ember OS images to microSD cards and USB drives.
#   make              build ember-flasher (the command line) for this computer
#   make gui          also build ember-flasher-gui, the window app (needs SDL2 and SDL2_ttf)
#   make test         write test images to loop devices and check them (Linux, needs root)
#   make install      PREFIX=/usr/local, DESTDIR for packaging (Linux)
#   make install-gui  the window app too, with a menu entry (Linux)
#
# Ready-to-run downloads (what CI attaches to releases), with SDL, xz and zlib
# built in so nothing else needs installing:
#   sh tools/get-deps.sh linux|windows|macos   builds them into deps/<system>
#   make package TARGET=linux|windows|macos    dist/ember-flasher-<system>...
# TARGET=windows cross-compiles with MinGW (x86_64-w64-mingw32-gcc) from Linux.

UNAME  := $(shell uname -s)
TARGET ?= $(if $(filter Darwin,$(UNAME)),macos,linux)

ifeq ($(TARGET),windows)
  ifeq ($(origin CC),default)
    CC = x86_64-w64-mingw32-gcc
  endif
  WINDRES  ?= x86_64-w64-mingw32-windres
  EXE       = .exe
  PLATFORM  = src/windows/platform-win32.c
  SYS_LIBS  = -lole32 -lshell32 -lpthread
  STATIC    = -static
  GUI_LINK  = -mwindows
  RES_CLI   = build/windows/cli-res.o
  RES_GUI   = build/windows/gui-res.o
else ifeq ($(TARGET),macos)
  PLATFORM  = src/macos/platform-macos.c src/posix/proc-posix.c
  SYS_LIBS  = -framework DiskArbitration -framework CoreFoundation -framework IOKit
  # one program for Apple silicon and Intel Macs, macOS 11 and newer
  MAC_ARCH ?= -arch arm64 -arch x86_64 -mmacosx-version-min=11.0
  CFLAGS   ?= -O2
  override CFLAGS  += $(MAC_ARCH)
  override LDFLAGS += $(MAC_ARCH)
  MAC_WARN  = -Wno-unknown-warning-option
else
  PLATFORM  = src/linux/platform-linux.c src/posix/proc-posix.c
endif

PKG_CONFIG ?= pkg-config
CFLAGS     ?= -O2
VERSION    ?= $(shell git describe --tags --always --dirty 2>/dev/null || echo development)
WARN        = -std=gnu11 -Wall -Wextra -Wno-format-truncation $(MAC_WARN)
DEFS        = -DEF_VERSION='"$(VERSION)"' -D_FORTIFY_SOURCE=2 -D_FILE_OFFSET_BITS=64

# libraries built by tools/get-deps.sh, when they're there; else the system's
DEPS ?= $(wildcard deps/$(TARGET))
ifneq ($(DEPS),)
  PKG = PKG_CONFIG_LIBDIR=$(abspath $(DEPS))/lib/pkgconfig $(PKG_CONFIG) --static
else
  PKG = $(PKG_CONFIG)
endif
LIBS     = $(shell $(PKG) --libs liblzma zlib 2>/dev/null || echo -llzma -lz)
INCS     = $(shell $(PKG) --cflags liblzma zlib 2>/dev/null)
SDL_CFLAGS = $(shell $(PKG) --cflags sdl2 SDL2_ttf)
SDL_LIBS   = $(shell $(PKG) --libs sdl2 SDL2_ttf) -lm

# shared by every operating system; the platform files are the part that differs
CORE     = src/main.c src/flash.c src/image.c src/sha256.c src/sums.c src/fetch.c
HDRS     = $(wildcard src/*.h src/posix/*.h)

# the window app: the same core, plus SDL for the window
GUI_SRC  = src/gui/app.c src/gui/draw.c src/gui/job.c
GUI_CORE = src/image.c src/sha256.c src/sums.c src/fetch.c $(PLATFORM)
GUI_HDRS = $(HDRS) $(wildcard src/gui/*.h)

PREFIX ?= /usr/local

all: ember-flasher$(EXE)

ember-flasher$(EXE): $(CORE) $(PLATFORM) $(HDRS) $(RES_CLI)
	$(CC) $(WARN) $(DEFS) $(INCS) $(CFLAGS) $(LDFLAGS) $(STATIC) -o $@ $(CORE) $(PLATFORM) $(RES_CLI) $(LIBS) $(SYS_LIBS) $(LDLIBS)

gui: ember-flasher$(EXE) ember-flasher-gui$(EXE)

ember-flasher-gui$(EXE): $(GUI_SRC) $(GUI_CORE) $(GUI_HDRS) $(RES_GUI)
	$(CC) $(WARN) $(DEFS) $(INCS) $(SDL_CFLAGS) $(CFLAGS) $(LDFLAGS) $(STATIC) $(GUI_LINK) -o $@ $(GUI_SRC) $(GUI_CORE) $(RES_GUI) $(LIBS) $(SDL_LIBS) $(SYS_LIBS) $(LDLIBS)

# Windows: the icon, and a manifest asking for administrator rights (writing
# a disk needs them) and UTF-8 file names
build/windows/%-res.o: src/windows/%.rc src/windows/ember-flasher.manifest src/windows/cli.manifest data/ember-flasher.ico
	@mkdir -p $(dir $@)
	$(WINDRES) -I src/windows -I data $< -o $@

package: gui
	sh tools/package.sh $(TARGET) $(VERSION)

sha256-test: tests/sha256-test.c src/sha256.c src/sha256.h
	$(CC) $(WARN) $(CFLAGS) -o $@ tests/sha256-test.c src/sha256.c

test: ember-flasher sha256-test
	./sha256-test
	sh tests/loop-test.sh ./ember-flasher

install: ember-flasher
	install -Dm755 ember-flasher $(DESTDIR)$(PREFIX)/bin/ember-flasher
	install -d $(DESTDIR)/usr/share/polkit-1/actions
	sed 's|@BINDIR@|$(PREFIX)/bin|' data/org.emberos.flasher.policy.in > $(DESTDIR)/usr/share/polkit-1/actions/org.emberos.flasher.policy

# the window app, its font and logo, and a menu entry
install-gui: install ember-flasher-gui
	install -Dm755 ember-flasher-gui $(DESTDIR)$(PREFIX)/bin/ember-flasher-gui
	install -Dm644 ../launcher/fonts/DejaVuSans-Bold.ttf $(DESTDIR)$(PREFIX)/share/ember-flasher/DejaVuSans-Bold.ttf
	install -Dm644 data/ember-mark.bmp $(DESTDIR)$(PREFIX)/share/ember-flasher/ember-mark.bmp
	install -Dm644 ../branding/png/ember-os-icon-512.png $(DESTDIR)$(PREFIX)/share/icons/hicolor/512x512/apps/ember-flasher.png
	install -d $(DESTDIR)$(PREFIX)/share/applications
	sed 's|@BINDIR@|$(PREFIX)/bin|' data/ember-flasher.desktop.in > $(DESTDIR)$(PREFIX)/share/applications/ember-flasher.desktop

clean:
	rm -rf ember-flasher ember-flasher-gui ember-flasher.exe ember-flasher-gui.exe sha256-test build dist

.PHONY: all gui package test install install-gui clean
