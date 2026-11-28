# libretro's cheat database (RetroArch menu > Cheats > Load Cheat File).
# The buildbot zip is rebuilt from libretro-database regularly; no fixed hash.
RETROARCH_CHEATS_VERSION = latest
RETROARCH_CHEATS_SOURCE = cheats.zip
RETROARCH_CHEATS_SITE = https://buildbot.libretro.com/assets/frontend
RETROARCH_CHEATS_LICENSE = various

define RETROARCH_CHEATS_EXTRACT_CMDS
	unzip -q $(RETROARCH_CHEATS_DL_DIR)/$(RETROARCH_CHEATS_SOURCE) -d $(@D)
endef

# about 28,000 small files: packed into one compressed squashfs image that
# S07cheats mounts at /usr/share/retroarch/cheats (saves ~200 MB of rootfs)
RETROARCH_CHEATS_DEPENDENCIES = host-squashfs

define RETROARCH_CHEATS_INSTALL_TARGET_CMDS
	rm -rf $(TARGET_DIR)/usr/share/retroarch/cheats $(TARGET_DIR)/usr/share/retroarch/cheats.sqfs
	mkdir -p $(TARGET_DIR)/usr/share/retroarch/cheats
	$(HOST_DIR)/bin/mksquashfs $(@D) $(TARGET_DIR)/usr/share/retroarch/cheats.sqfs \
		-comp xz -noappend -quiet -all-root -e .stamp_built .stamp_configured .stamp_downloaded \
		.stamp_extracted .stamp_patched .stamp_staging_installed .stamp_target_installed .files-list.txt \
		.files-list-host.txt .files-list-staging.txt .br_filelist .applied_patches_list
endef

$(eval $(generic-package))
