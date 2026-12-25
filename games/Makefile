# Ember OS's built-in games (they show under Ports).
#   make            build them (CC and PKG_CONFIG for a cross build)
#   make install DESTDIR=...
CC      ?= gcc
PKG_CONFIG ?= pkg-config
CFLAGS  ?= -O2
WARN     = -std=gnu11 -Wall -Wextra -Wno-format-truncation
SDLFLAGS = $(shell $(PKG_CONFIG) --cflags sdl2 SDL2_ttf SDL2_image)
SDLLIBS  = $(shell $(PKG_CONFIG) --libs sdl2 SDL2_ttf SDL2_image) -lm
GAMES    = tictactoe solitaire aetherwake honeyace snake emberling bastion brightguard

all: $(addprefix ember-,$(GAMES))

ember-bastion: bastion/scene.h bastion/draw.h
ember-brightguard: $(wildcard brightguard/*.h brightguard/faces/*.png brightguard/dolls/*.png brightguard/dolls/*.h brightguard/folk/*.png brightguard/folk/*.h brightguard/films/*.png brightguard/films/*.h)

ember-%: %/main.c common/eg.h
	$(CC) $(WARN) -Icommon -I$* $(SDLFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< $(SDLLIBS)

# the Ports list: one launch script and one cover per game
TITLE_tictactoe = Tic Tac Toe
TITLE_solitaire = Felt Solitaire
TITLE_aetherwake = Aetherwake
TITLE_honeyace = Honey Ace
TITLE_emberling = Emberling
TITLE_snake = Snake
TITLE_bastion = Bastion
TITLE_brightguard = Brightguard

install: all
	install -d $(DESTDIR)/usr/bin $(DESTDIR)/usr/share/ember/ports/images
	for g in $(GAMES); do install -m 0755 ember-$$g $(DESTDIR)/usr/bin/ember-$$g; done
	for g in aetherwake honeyace; do install -d $(DESTDIR)/usr/share/ember/games/$$g; \
		install -m 0644 $$g/assets/* $(DESTDIR)/usr/share/ember/games/$$g/; done
	$(foreach g,$(GAMES),printf '#!/bin/sh\n# Built into Ember OS: $(TITLE_$(g))\nexec /usr/bin/ember-$(g)\n' > "$(DESTDIR)/usr/share/ember/ports/$(TITLE_$(g)).sh"; \
		chmod 0755 "$(DESTDIR)/usr/share/ember/ports/$(TITLE_$(g)).sh"; \
		install -m 0644 $(g)/cover.png "$(DESTDIR)/usr/share/ember/ports/images/$(TITLE_$(g))-image.png";)

# for the desktop launcher: the games beside it, found through PATH
PREFIX ?= /usr/local
BUILD  ?= .
install-desktop:
	install -d $(BUILD) $(DESTDIR)$(PREFIX)/bin $(DESTDIR)$(PREFIX)/share/ember/ports/images
	for g in $(GAMES); do $(CC) $(WARN) -Icommon -I$$g $(SDLFLAGS) $(CFLAGS) $(LDFLAGS) -o $(BUILD)/ember-$$g $$g/main.c $(SDLLIBS) || exit 1; \
		install -m755 $(BUILD)/ember-$$g $(DESTDIR)$(PREFIX)/bin/; done
	for g in aetherwake honeyace; do install -d $(DESTDIR)$(PREFIX)/share/ember/games/$$g; \
		install -m644 $$g/assets/* $(DESTDIR)$(PREFIX)/share/ember/games/$$g/; done
	$(foreach g,$(GAMES),printf '#!/bin/sh\n# Built into Ember OS: $(TITLE_$(g))\nexec ember-$(g)\n' > "$(DESTDIR)$(PREFIX)/share/ember/ports/$(TITLE_$(g)).sh"; \
		install -m644 $(g)/cover.png "$(DESTDIR)$(PREFIX)/share/ember/ports/images/$(TITLE_$(g))-image.png";)

clean:
	rm -f $(addprefix ember-,$(GAMES))

.PHONY: all install install-desktop clean
