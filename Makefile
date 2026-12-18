# EmberOS for Anbernic RG34XX
#   make            build the SD card image (first run: 1-3 hours)
#   make menuconfig change Buildroot options (packages, cores...)
#   make linux-rebuild / ember-launcher-rebuild / ... any Buildroot target
#   make launcher   build + run the launcher on this PC (make desktop: only build it)
#   make flash DEV=/dev/sdX   write the image to an SD card (erases it)
#   make update DEV=/dev/sdX  update an EmberOS card in a card reader (keeps games)
#   make push [IP=x.x.x.x]    update over Wi-Fi (device: Settings > Update)
#   make release              public build (no developer key) packed for GitHub in output/release
#   make flasher              build Ember Flasher (flasher/ember-flasher), which writes cards from a release
BUILDROOT_VERSION := 2026.08.2
BR      := $(CURDIR)/third_party/buildroot
OUT     := $(CURDIR)/output
EXT     := $(CURDIR)/external
IMAGE   := $(OUT)/images/emberos-rg34xx.img
# the kernel's version banner names its builder: not whoever builds this
export KBUILD_BUILD_USER := ember
export KBUILD_BUILD_HOST := emberos
BRMAKE  := $(MAKE) -C $(BR) O=$(OUT) BR2_EXTERNAL=$(EXT)

# Buildroot doesn't notice changes to our own sources (games/, launcher/): build
# those packages again when a file in them is newer than their last build.
newer = $(shell find $$(git ls-files -co --exclude-standard -- $(2) external/package/$(1)) -newer $(OUT)/build/$(1)-1.0/.stamp_built 2>/dev/null | head -1)
CHANGED = $(if $(call newer,ember-launcher,launcher),ember-launcher-rebuild) $(if $(call newer,ember-games,games),ember-games-rebuild)

all: $(OUT)/.config
	$(if $(strip $(CHANGED)),$(BRMAKE) $(CHANGED))
	$(BRMAKE)
	@echo; echo "Image ready: $(IMAGE)"

$(BR)/Makefile:
	git clone --depth 1 -b $(BUILDROOT_VERSION) https://gitlab.com/buildroot.org/buildroot.git $(BR)

$(OUT)/.config: $(BR)/Makefile $(EXT)/configs/emberos_rg34xx_defconfig
	$(BRMAKE) emberos_rg34xx_defconfig

defconfig: $(BR)/Makefile
	$(BRMAKE) emberos_rg34xx_defconfig

savedefconfig:
	$(BRMAKE) savedefconfig BR2_DEFCONFIG=$(EXT)/configs/emberos_rg34xx_defconfig

# the launcher as an app for this computer, in output/desktop, with its own
# RetroArch and emulators (needs SDL2 and SDL2_ttf; the first build takes a
# while; EMULATORS=no leaves them out)
DESKTOP_WORK := $(OUT)/desktop-build
desktop: export PKG_CONFIG_PATH := $(DESKTOP_WORK)/sdl/lib/pkgconfig:$(PKG_CONFIG_PATH)
desktop:
	@pkg-config --exists sdl2 SDL2_ttf || { echo "Install SDL2 and SDL2_ttf (with their headers) first"; exit 1; }
	@pkg-config --exists SDL2_image || tools/desktop-emulators.sh $(OUT)/desktop sdl2_image
	@test "$(EMULATORS)" = no || tools/desktop-emulators.sh $(OUT)/desktop || echo "(the launcher works without the ones that failed)"
	$(MAKE) -C launcher -B install-desktop PREFIX=$(OUT)/desktop VERSION="$(shell git describe --always --dirty 2>/dev/null)"
	$(MAKE) -C games install-desktop PREFIX=$(OUT)/desktop BUILD=$(OUT)/desktop/build

launcher: desktop
	$(OUT)/desktop/bin/ember

# a package for other Linux computers (output/release), built in Debian 12 so it
# runs on distributions from about 2022 on (needs podman or docker): a tarball
# and an AppImage (APPIMAGE=no: only the tarball)
package-desktop:
	tools/desktop-container.sh

# Ember Flasher: writes release images to cards, checking them (flasher/README.md)
flasher:
	$(MAKE) -C flasher

flash: $(IMAGE)
	@test -n "$(DEV)" || { echo "usage: make flash DEV=/dev/sdX  (check with lsblk!)"; exit 1; }
	@lsblk -no NAME,SIZE,MODEL,TRAN $(DEV)
	@read -p "Erase everything on $(DEV)? Type yes: " a && [ "$$a" = yes ]
	sudo dd if=$(IMAGE) of=$(DEV) bs=4M conv=fsync status=progress

# Update an EmberOS card in place: rewrites only BOOT (p1) and rootfs (p2),
# keeping the ROMS partition (games, saves, Wi-Fi networks) untouched.
update:
	@test -n "$(DEV)" || { echo "usage: make update DEV=/dev/sdX  (check with lsblk!)"; exit 1; }
	@test -f $(OUT)/images/rootfs.ext4 || { echo "build first: make"; exit 1; }
	@case "$(DEV)" in *mmcblk*|*nvme*|*loop*) P=p;; *) P=;; esac; \
	 lsblk -no NAME,SIZE,LABEL $(DEV); \
	 test "$$(lsblk -no LABEL $(DEV)$${P}1)" = BOOT || { echo "$(DEV) doesn't look like an EmberOS card"; exit 1; }; \
	 read -p "Update EmberOS on $(DEV) (ROMS is kept)? Type yes: " a && [ "$$a" = yes ] || exit 1; \
	 for n in 1 2 3; do udisksctl unmount -b $(DEV)$${P}$$n >/dev/null 2>&1; done; \
	 sudo dd if=$(OUT)/images/boot.vfat of=$(DEV)$${P}1 bs=4M conv=fsync status=progress && \
	 sudo dd if=$(OUT)/images/rootfs.ext4 of=$(DEV)$${P}2 bs=4M conv=fsync status=progress && sync && echo "Updated."

# Developer shell on the device (developer builds only)
#   make ssh [IP=x.x.x.x]   (default: the address make push last found)
ssh:
	@ssh -i .dev/emberos_ed25519 -o StrictHostKeyChecking=accept-new -o UserKnownHostsFile=.dev/known_hosts root@$(or $(IP),$(shell cat .dev/last_ip 2>/dev/null))

# Over-Wi-Fi update: the device must have Settings > Update open.
push:
	@python3 tools/ember-push.py $(IP)

# source files, not Buildroot targets
$(EXT)/configs/emberos_rg34xx_defconfig: ;

%: $(OUT)/.config
	$(BRMAKE) $@

# Public build: leaves the developer SSH key out, then packs the files a GitHub
# release needs. Rebuilds the root filesystem so no key from a developer build
# is left behind.
release:
	rm -rf $(OUT)/target/root/.ssh
	EMBER_RELEASE=1 $(MAKE) all
	python3 tools/ember-release.py

.PHONY: all defconfig savedefconfig desktop launcher package-desktop flasher flash update push ssh release
