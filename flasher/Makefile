# Ember Flasher: writes Ember OS images to microSD cards and USB drives.
#   make              build ember-flasher for this computer (Linux for now)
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

PREFIX ?= /usr/local

all: ember-flasher

ember-flasher: $(CORE) $(PLATFORM) $(HDRS)
	$(CC) $(WARN) $(DEFS) $(INCS) $(CFLAGS) $(LDFLAGS) -o $@ $(CORE) $(PLATFORM) $(LIBS) $(LDLIBS)

sha256-test: tests/sha256-test.c src/sha256.c src/sha256.h
	$(CC) $(WARN) $(CFLAGS) -o $@ tests/sha256-test.c src/sha256.c

test: ember-flasher sha256-test
	./sha256-test
	sh tests/loop-test.sh ./ember-flasher

install: ember-flasher
	install -Dm755 ember-flasher $(DESTDIR)$(PREFIX)/bin/ember-flasher
	install -d $(DESTDIR)/usr/share/polkit-1/actions
	sed 's|@BINDIR@|$(PREFIX)/bin|' data/org.emberos.flasher.policy.in > $(DESTDIR)/usr/share/polkit-1/actions/org.emberos.flasher.policy

clean:
	rm -f ember-flasher sha256-test

.PHONY: all test install clean
