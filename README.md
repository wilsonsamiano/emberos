# EmberOS

A small, fast retro-gaming OS for the **Anbernic RG34XX** (Allwinner H700),
built with Buildroot from open-source parts, with its own launcher.

> **Alpha.** EmberOS works day to day on the developer's own RG34XX, but expect
> rough edges. Keep a copy of your saves. The RG34XX-SP and other H700 devices
> are not supported yet.

## Features

- **Launcher**: a quick home screen of your systems, plus Favorites (press Y on a game), Recent,
  2 Players and 3-4 Players lists, each of which can be switched off. Box art is shown, and
  can be downloaded on the device.
- **Your existing card works**: put a Knulli/Batocera/muOS card in the second slot and its
  `roms`, box art, player counts and multi-disc `.m3u` games show up as they are.
- **Themes**: 8 built-in themes, all 28 RetroArch RGUI themes, and your own (a small text
  file, optionally with a wallpaper, font and console pictures). RetroArch's in-game menu
  can match the theme.
- **Multiplayer**: Bluetooth and USB controllers as players 2-5. Multitap and 4-player
  adapters are switched on automatically. You can also play online through RetroArch's
  relay and lobby, or on your own Wi-Fi.
- **Ports**: PortMaster runs here, with decomp and PC games such as Super Mario 64, Sonic,
  Doom and Cave Story (what runs depends on each port and this device's 1 GB of RAM).
  Download it from Settings › PortMaster.
- **D-pad filter** for the RG34XX's false diagonals (Light, Strong, or 4-way only), set
  globally or per game.
- **Battery care**: a charge limit (60-90%), a "run from the charger" mode for TV/dock
  sessions, and a battery history chart.
- **Companion web app** on your Wi-Fi. Use it to upload games, BIOS files and themes;
  download saves; change settings; install updates; and run diagnostics.
- **Updates** over Wi-Fi from GitHub releases (Settings › Update). Installing always
  needs a press on the device itself.
- RetroAchievements, sleep on the power button, quick resume, and per-game options (X on
  a game).

Systems so far: Game Boy, Game Boy Color, Game Boy Advance, NES/Famicom,
Super Nintendo, Mega Drive/Genesis, Master System, Game Gear, PlayStation, Ports.

## Install

1. Download `emberos-rg34xx-<version>.img.xz` from
   [Releases](../../releases).
2. Write it to a microSD card (8 GB or more) with
   [Raspberry Pi Imager](https://www.raspberrypi.com/software/) ("Use custom")
   or [balenaEtcher](https://etcher.balena.io/). This erases the card.
3. Put the card in the **first** slot (TF1) and power on. On first boot the
   rest of the card becomes the `ROMS` drive (exFAT), which you can open from any
   computer.

Games go in `ROMS/<system>/` (`gb gbc gba nes snes md sms gg psx ports`), and BIOS
files in `ROMS/bios/` (PlayStation needs e.g. `scph5501.bin`). A game can also sit in a
folder of its own. Your second SD card is read too.

Later updates: **Settings › Update EmberOS** on the device. Your games, saves and settings
are kept.

## Controls

| Where      | Button                                                                                      |
|------------|---------------------------------------------------------------------------------------------|
| Launcher   | D-pad move, A open/play, B back, X game options, Y favorite, L/R page, START or FN menu      |
| In a game  | SELECT+START quit, FN RetroArch menu, SELECT+R1/L1 save/load state                           |
| In a port  | the port's own quit, or hold SELECT+START for 2 seconds                                      |

## Make your own theme

Put `MyTheme.ini` in `ROMS/themes/` (or upload it in the companion app under
*Other › Themes*):

    name = Midnight
    background = #101018
    panel = #1c1c2a
    text = #f0f0f0
    dim = #8a8aa0
    accent = #ff5ca8
    accent2 = #ffd166
    # optional, relative to the file:
    wallpaper = midnight.png      # 720x480
    wallpaper_dim = 40            # 0-100
    font = midnight.ttf
    icons = midnight-icons        # folder of gb.png, psx.png, favorites.png...

A folder `ROMS/themes/Midnight/theme.ini` (with `icons/` beside it) works too, and
RetroArch RGUI theme files (`.cfg`) can be dropped in unchanged.

## Build it yourself

Needs about 30 GB free and these host tools (Arch:
`sudo pacman -S --needed base-devel wget bc cpio rsync unzip python`):

    make                  # downloads Buildroot, builds everything -> output/images/emberos-rg34xx.img
    make flash DEV=/dev/sdX
    make push             # send a new build to the device over Wi-Fi (Settings › Update open)
    make release          # public build (no developer SSH key), packed for GitHub in output/release

| Layer        | What                                                                         |
|--------------|------------------------------------------------------------------------------|
| Bootloader   | TF-A v2.12 (BL31) + U-Boot 2026.01, LPDDR4 settings from ROCKNIX             |
| Kernel       | Linux 7.2 + ROCKNIX's H700 patch set and RG34XX device tree                  |
| Graphics     | Mesa Panfrost (Mali-G31), KMS/DRM, GLES                                      |
| Front end    | `launcher/`: Ember, our own C + SDL2 launcher, web companion and daemons     |
| Emulation    | RetroArch 1.22.2 + gambatte, mGBA, FCEUmm, Snes9x2010, Genesis Plus GX, PCSX ReARMed |

SD card layout: U-Boot SPL at 8 KiB; p1 `BOOT` (FAT32: kernel, device tree,
extlinux); p2 rootfs (ext4); p3 `ROMS` (exFAT, made on first boot). Systems are
defined in `external/board/rg34xx/rootfs-overlay/etc/ember/systems.cfg`.

Hacking: `make launcher` runs the launcher on your PC (arrows, Enter, Esc, Tab).
Logs on the device are in `/tmp/ember.log`, `/tmp/retroarch.log` and
`/tmp/ember-port.log`; serial console on the UART pads at 115200.

## License and credits

EmberOS's own code (launcher, scripts, build setup) is licensed under
[GPL-3.0](LICENSE). It builds on:

- [ROCKNIX](https://github.com/ROCKNIX/distribution) (GPL-2.0): kernel patches, device
  trees, panel init data, U-Boot DRAM config and the joypad driver. The commit used is in
  `external/board/rg34xx/ROCKNIX_COMMIT`.
- [Buildroot](https://buildroot.org), [Linux](https://kernel.org),
  [RetroArch and the libretro cores](https://www.libretro.com) under their own licenses.
- RetroArch RGUI themes and wallpapers from
  [retroarch-assets](https://github.com/libretro/retroarch-assets) (CC BY 4.0), in
  `launcher/themes/retroarch/`.
- [PortMaster](https://portmaster.games) is downloaded on the device on request and is not
  part of EmberOS. Box art comes from
  [libretro-thumbnails](https://github.com/libretro-thumbnails); player counts come from
  [libretro-database](https://github.com/libretro/libretro-database).

EmberOS ships no games or BIOS files. Use your own legally made copies.
