CC      ?= gcc
PKG_CONFIG ?= pkg-config
CFLAGS  ?= -O2
WARN    = -std=gnu11 -Wall -Wextra -Wno-format-truncation
EMBER_CFLAGS = $(WARN) $(shell $(PKG_CONFIG) --cflags sdl2 SDL2_ttf SDL2_image)
EMBER_LIBS   = $(shell $(PKG_CONFIG) --libs sdl2 SDL2_ttf SDL2_image) -lm

all: ember ember-hwd ember-web ember-flash ember-padd ember-logd

ember: src/main.c
	$(CC) $(EMBER_CFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< $(EMBER_LIBS) $(LDLIBS)

ember-hwd: src/hwd.c
	$(CC) $(WARN) $(CFLAGS) $(LDFLAGS) -o $@ $<

ember-padd: src/padd.c
	$(CC) $(WARN) $(CFLAGS) $(LDFLAGS) -o $@ $<

ember-logd: src/logd.c
	$(CC) $(WARN) $(CFLAGS) $(LDFLAGS) -o $@ $<

ember-web: src/web.c
	$(CC) $(WARN) $(CFLAGS) $(LDFLAGS) -o $@ $<

# static: runs from RAM while the rootfs is overwritten
ember-flash: src/flash.c
	$(CC) $(WARN) $(CFLAGS) $(LDFLAGS) -static -o $@ $<

clean:
	rm -f ember ember-hwd ember-web ember-flash ember-padd ember-logd

.PHONY: all clean

# system pictures: SVGs drawn by icons/gen.py, PNGs committed (needs rsvg-convert)
icons:
	cd icons && python3 -I gen.py svg
	mkdir -p icons/png
	for f in icons/svg/*.svg; do rsvg-convert -w 112 -h 112 $$f -o icons/png/$$(basename $$f .svg).png; done

.PHONY: icons
