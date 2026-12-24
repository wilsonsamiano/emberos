# Ember OS

A small, fast retro-gaming OS for the **Anbernic RG34XX** (Allwinner H700),
built with Buildroot from open-source parts, with its own launcher.

> **Beta.** Ember OS works day to day on the developer's own RG34XX, but expect
> rough edges. Keep a copy of your saves. The RG34XX-SP (including the newer
> v2 screen), RG35XX Plus, RG35XX H, RG35XX SP and RG35XX 2024 have experimental
> builds: they should work, but nobody has reported back on them yet. See
> [Which file is mine?](RELEASE_NOTES.md) and tell us how it went in
> [Issues](https://github.com/wilsonsamiano/emberos/issues).

## Devices

Each device has its own card image, `emberos-<id>-<version>.img.xz`
(`external/board/rg34xx/devices.txt` lists them).

| Device | Image id | Status | Screen |
|---|---|---|---|
| Anbernic RG34XX | `rg34xx` | Supported | 720×480 |
| Anbernic RG34XX-SP | `rg34xx-sp`, newer screen `rg34xx-sp-v2-panel` | Experimental | 720×480 |
| Anbernic RG35XX Plus / H / SP / 2024 | `rg35xx-plus`, `rg35xx-h`, `rg35xx-sp`, `rg35xx-2024` | Experimental | 640×480 |
| Anbernic RG40XX H | `rg40xx-h`, newer screen `rg40xx-h-v2-panel` | Experimental | 640×480, two sticks |
| Anbernic RG40XX V | `rg40xx-v`, newer screen `rg40xx-v-v2-panel` | Experimental | 640×480 |
| Anbernic RG CubeXX | `rgcubexx` | Experimental | 720×720: the 4:3 layout, a little larger |
| Anbernic RG28XX | `rg28xx` | Experimental | 480×640 panel on its side: the picture is turned |

Experimental means it builds and should work, but nobody has run it on that
handheld yet. If the screen stays black or is upside down, or buttons are wrong,
please open an issue with the device and screen version. On the RG28XX, if the
picture is upside down, put a file named `lcd_rotate` holding `90` in
`ROMS/.ember/` and restart. The stick lights on the RG40XX and CubeXX aren't
controlled yet.

## Features

- **Launcher**: a quick home screen of your systems, plus Favorites (press Y on a game), Recent,
  2 Players and 3-4 Players lists, each of which can be switched off. Box art is shown, and can
  be downloaded on the device. **Game switcher**: press SELECT to flip through your recent games,
  each showing where you left off.
- **30+ systems**: Game Boy/Color/Advance, NES, SNES, Nintendo 64, Nintendo DS, Virtual Boy,
  Mega Drive, Master System, Game Gear, SG-1000, Sega CD, 32X, Dreamcast, NAOMI/Atomiswave,
  PlayStation, PSP, arcade (FBNeo and MAME 2003-Plus), Neo Geo, Neo Geo Pocket/Color, PC Engine/CD,
  WonderSwan/Color, Atari 2600/7800/Lynx, MSX, and Ports. Also SuperGrafx, Neo Geo CD,
  Pokémon Mini, Game & Watch, Supervision, ColecoVision, Intellivision, Vectrex, Odyssey 2,
  Channel F, Atari 5200/800, 3DO, Commodore 64, Amiga, Amstrad CPC, ZX Spectrum, X68000,
  DOS, PICO-8, Doom, Quake and Wolfenstein 3D.
- **Your existing card works**: put a Knulli/Batocera/muOS card in the second slot and its
  `roms` and multi-disc `.m3u` games show up as they are. So does everything those systems
  downloaded: box art, video previews, descriptions, release year, genre, developer,
  rating, player counts and play time. That comes from `gamelist.xml`, ES-DE's
  `downloaded_media` and muOS's catalogue, wherever it is on either card. Nothing is
  moved, so the card keeps working in the other OS. Pictures get small fast copies, and
  Ember OS's own downloaded art can be written back in the same shared format.
- **Search**: Search in the middle of the home screen's top bar (UP, or R2 anywhere) looks through every console;
  DOWN goes to a row of round buttons (calendar, photos, music, videos, clock) with Settings at its end;
  R2 in a console's list searches just that console.
- **Discovery**: a Discover list picks well-rated games you haven't played, leaning toward
  the genres you play most, and changes every day. Video previews play when you rest on a
  game. An "About this game" page shows its details. After a few idle minutes a
  screensaver plays game footage from your library; press A to play that game.
- **Your library, your way**: Ember counts how long you play each game (shown in Recent and
  About this game, added to any play time Knulli/Batocera recorded), and a Most played list
  ranks them. Make your own collections ("Couch co-op", "RPGs to finish") from a game's X menu;
  each one becomes a Home tile. Hide games you never want to see (BIOS files, duplicates,
  translations) with X > Hide game; Settings > Library > Hidden games brings them back.
- **Look**: 8 built-in themes, all 28 RetroArch RGUI themes, and your own, made with a live
  preview in the companion app's Themes tab: colours, wallpaper, font, corner roundness,
  flat/glass/gloss style, console pictures, a start-up picture and sound. Game lists show as a
  list, a grid of covers or a shelf of game boxes. RetroArch's in-game menu can match
  the theme. There's also a custom boot logo and 5 languages (English, Español, Português,
  Français, Deutsch).
- **Screen**: filters (sharp pixels, LCD grid, CRT, scanlines, Game Boy green), a picture
  size (original shape, whole pixels, or stretched to fill the screen), and bezels: a frame
  in your theme's colours or artwork round the game, from The Bezel Project or your own
  (see [BEZELS.md](BEZELS.md)). Each game can have its own filter and bezel.
- **In a game**: fast-forward, rewind, screenshots, a cheat database, and quick resume.
- **Controllers**: a Bluetooth or USB controller plays as player 1 alongside the built-in
  controls, so you can carry on a single-player game with it. Xbox and PlayStation pads
  work by their labels (A or Cross confirms), and the on-screen hints use that pad's
  button names.
- **Multiplayer**: Switch-style. Bluetooth and USB controllers each play as their own player in games
  for two or more, on the built-in screen or a TV. Before such a game, "Who's playing?" shows the
  players; press A on each controller to join in order (B leaves), or Y to pair a new controller
  right there. Also in Settings › Controls › Controllers & players. Multitap and 4-player
  adapters are switched on automatically. You can also play online through RetroArch's
  relay and lobby, or on your own Wi-Fi: when one device hosts a game, the others on the
  same Wi-Fi show a **Play together** tile on Home that joins it, with no address to type.
- **Ports**: PortMaster runs here, with decomp and PC games such as Super Mario 64, Sonic,
  Doom and Cave Story (what runs depends on each port and this device's 1 GB of RAM).
  Download it from Settings › PortMaster. Built-in games are under Ports, too: Apotris
  (a block-stacking puzzle game, [AGPL-3.0](https://gitea.com/akouzoukos/apotris)),
  Tic Tac Toe, Felt Solitaire, Snake, Aetherwake, Honey Ace, Emberling, Bastion and
  [Brightguard](games/brightguard/README.md), a small online world for up to six with no server.
- **Game streaming** from your PC with Moonlight (Sunshine or GameStream on the PC).
- **TV out** over HDMI (experimental). The picture and sound move to the TV when you plug it
  in. On a widescreen TV the launcher is laid out wide, games keep their shape, PSP games
  fill the screen, and N64 and Dreamcast games use their widescreen modes.
  **TV mode** fits the couch: bigger home tiles, text and list rows, and games shown as box
  art (the TV keeps its own game list view). When the TV connects, the Controllers screen
  opens so everyone presses A to join, and with no controller around Bluetooth searches and
  pairs the first one in pairing mode. Settings > TV turns these off and shrinks the picture
  for TVs that cut its edges off.
  The TV's own remote works Ember OS over HDMI-CEC, when the TV has it switched on
  (Anynet+, Bravia Sync, SimpLink...): arrows, OK (A) and Back (B), channel up/down for
  L/R (the Calendar's views, pages), Play for START, the colour keys for X, Y, SELECT and
  M, and Stop to leave a game. Plugging in wakes the TV and switches it to the device.
  A remote with only arrows, OK and Back reaches everything: hold OK for the screen's
  options (new event, today, display mode, a game's menu...), hold Back for the sleep and
  power menu, and press up from the top of the Calendar or Clock to switch views or tabs.
- **D-pad filter** for the RG34XX's false diagonals (Light, Strong, or 4-way only), set
  globally or per game.
- **Rumble**: works across the built-in vibration motor and Bluetooth/USB controllers for
  games made with rumble (PlayStation DualShock, N64 Rumble Pak with automatic Memory Pak
  detection, Dreamcast Jump Pack, GBA Game Boy Player & rumble carts, GBC rumble carts,
  arcade, ports, built-in games, and Moonlight streaming) — plus added memory-watch rumble
  for over 4,100 classic games across SNES, NES, GBA, GB/GBC, Mega Drive, Master System,
  Game Gear, pre-DualShock PS1, PSP, DS, PC Engine and more without altering gameplay or
  affecting RetroAchievements hardcore mode. Configurable globally or per game.
- **Battery care**: a charge limit (60-90%). When you plug in, it asks whether to charge or
  to run from the charger, and charges if you don't answer. While it runs from the charger, a battery
  below 50% is first charged back to your limit (or 80%). There's a battery history chart,
  performance modes (battery saver, balanced, maximum, also per game), and auto power-off
  after a long sleep, with your game saved first.
- **Save sync** with your computer or phone through Syncthing, and **cloud saves**: backups
  and sync between the handheld, PC and Android through Google Drive, Dropbox, OneDrive and
  more with rclone ([CLOUD-SAVES.md](CLOUD-SAVES.md)).
- **Music and Videos** on the Home screen: your own songs (by folder, with covers, shuffle and repeat) keep playing while you browse, and in games if you like (Settings › Sound › Music in games); videos play full screen and pick up where you stopped. Hide both in Settings › Library › Home screen.
- **BIOS & game check** (Settings › Library): which BIOS files each console needs, whether
  yours are good copies (MD5), and where they go. "Check games" hashes your cartridge games
  against the No-Intro lists of good dumps and finds broken zips, missing disc tracks, wrong
  letter case and files Ember can't open. Ember never downloads BIOS files.
- **Companion web app** on your Wi-Fi. Use it to upload games, BIOS files, themes and music;
  download saves; change settings; see the battery chart; install updates; and run
  diagnostics.
- **USB**: Settings › Network › Use the card on a computer shows both SD cards as USB drives. Your own
  files go in the `music`, `videos` and `photos` folders.
- **Updates** over Wi-Fi from GitHub releases (Settings › Update), or without Wi-Fi: copy the release's
  `emberos-<device>-<version>.img.xz` into the `update` folder over USB. Installing always
  needs a press on the device itself.
- **Problem reports**: a diagnostic log on the card survives freezes and resets. Settings ›
  System › Problem report (or the companion app) saves it as a text file without network names,
  addresses, accounts or game names, to attach to an [issue](../../issues). Nothing is
  sent by itself.
- RetroAchievements, sleep on the power button, and per-game options (X on a game).
- **Choose the emulator** for a game or a whole console: X on a game > Emulator. LEFT/RIGHT
  picks one for that game, A makes it the default for all of that console's games. Only
  emulators this device runs well are offered (on the handheld: Gambatte or mGBA for Game Boy,
  Genesis Plus GX or PicoDrive for Sega, FBNeo or MAME 2003-Plus for arcade...). Other light
  cores can be put in a `cores` folder on the games card.

## Install

1. Download `emberos-rg34xx-<version>.img.xz` from
   [Releases](../../releases).
2. Write it to a microSD card (8 GB or more) with
   [Raspberry Pi Imager](https://www.raspberrypi.com/software/) ("Use custom")
   or [balenaEtcher](https://etcher.balena.io/). This erases the card.
   On Linux, Ember's own [flasher](flasher/README.md) does steps 1 and 2:
   `make flasher`, then `flasher/ember-flasher flash --model rg34xx`.
3. Put the card in the **first** slot (TF1) and power on. On first boot the
   rest of the card becomes the `ROMS` drive (exFAT), which you can open from any
   computer.

Games go in `ROMS/<system>/` (folder names as on Knulli/Batocera: `gb gba nes snes n64 nds
psx psp dreamcast fbneo mame neogeo pcengine megadrive ...`, see
`external/board/rg34xx/rootfs-overlay/etc/ember/systems.cfg`), and BIOS files in `ROMS/bios/`
(PlayStation needs e.g. `scph5501.bin`, Neo Geo `neogeo.zip`, PC Engine CD `syscard3.pce`). A game can also sit in a
folder of its own. Your second SD card is read too.

Later updates: **Settings › Update Ember OS** on the device. Your games, saves and settings
are kept.

## Controls

| Where      | Button                                                                                      |
|------------|---------------------------------------------------------------------------------------------|
| Launcher   | D-pad move, A open/play, B back, X game options, Y favorite, SELECT game switcher, L/R page, START or M menu, M+volume rocker brightness |
| In a game  | START+M quit, M RetroArch menu, SELECT+R1/L1 save/load state, SELECT+X screenshot. Hold R2 to fast-forward (at the speed in Settings › Controls › Fast-forward speed, 2x by default; music keeps its normal pitch, Settings › Fast-forward sound) and L2 to rewind; on consoles that use L2/R2 (PlayStation, PSP, N64, Dreamcast, DS, arcade...) rewind is SELECT+L2. SELECT+R2 steps fast-forward through 2x, 3x, 4x, 6x, Max and off on every console (also in the Linux app, up to 10x, and in the Android app's own player, where a >> button on screen does it too) |
| In a port or stream | the port's own quit, or START+M                               |

On every console A confirms and B cancels, like in the launcher (prefer the
bottom button? Settings › Confirm button swaps them everywhere). PlayStation and
PSP games put Cross on A, or Circle for Square and Japanese games (each game can be
switched with X > "A button is"). The other buttons follow positions. Press X on any game > **Controls** to see each console's layout
and remap buttons for that game or for every game on the console. The RG34XX has
no analog sticks, so the d-pad also works as the stick for N64, PSP and Dreamcast
(per-game option "D-pad acts as"). N64 C-buttons: hold R2 + A/B/X/Y. DS touch
screen: hold L2, move the stylus with the d-pad, tap with A.

## Make your own theme

Open the companion app's **Themes** tab: start from any theme, change the colours, add a
wallpaper, font, console pictures and a start-up sound, and see the launcher change as you
go. **Save to the device and use it** puts it on the device as a folder in `ROMS/themes/`
with a `theme.ini` you can also write by hand:

    name = Midnight
    background = #101018
    panel = #1c1c2a
    text = #f0f0f0
    dim = #8a8aa0
    accent = #ff5ca8
    accent2 = #ffd166
    style = Glass                 # Flat, Glass or Gloss
    roundness = 140               # corners: 0 square, 100 normal
    wallpaper = wallpaper.jpg     # 720x480
    wallpaper_dim = 40            # 0-100
    font = font.ttf
    icons = .                     # gb.png, psx.png... in this folder

Every key is in [THEMES.md](THEMES.md). Copy a theme's folder to share it. RetroArch RGUI
theme files (`.cfg`) can be dropped in unchanged.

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
| Kernel       | Linux 7.2 + ROCKNIX's H700 patch set and device trees                        |
| Graphics     | Mesa Panfrost (Mali-G31), KMS/DRM, GLES                                      |
| Front end    | `launcher/`: Ember, our own C + SDL2 launcher, web companion and daemons     |
| Emulation    | RetroArch 1.22.2 + gambatte, mGBA, FCEUmm, Snes9x2010, Genesis Plus GX, PCSX ReARMed, Mupen64Plus-Next, DeSmuME 2015, PPSSPP, Flycast, FBNeo, MAME 2003-Plus, PicoDrive, Beetle PCE Fast/NeoPop/WonderSwan/VB, Stella 2014, ProSystem, Handy, blueMSX, Beetle SuperGrafx, NeoCD, PokeMini, Game & Watch, Potator, Gearcoleco, FreeIntv, vecx, O2EM, FreeChaF, Atari800, Opera, VICE, PUAE, Caprice32, Fuse, PX68k, DOSBox Pure, FAKE-08, PrBoom, TyrQuake, ECWolf |

SD card layout: U-Boot SPL at 8 KiB; p1 `BOOT` (FAT32: kernel, device tree,
extlinux); p2 rootfs (ext4); p3 `ROMS` (exFAT, made on first boot). Systems are
defined in `external/board/rg34xx/rootfs-overlay/etc/ember/systems.cfg`.

Hacking: `make launcher` runs the launcher on your PC (arrows, Enter, Esc, Tab).
Logs on the device are in `/tmp/ember.log`, `ROMS/.ember/logs/retroarch.log` (the last game) and
`/tmp/ember-port.log`; serial console on the UART pads at 115200.

## Support

Ember OS is free. If you enjoy it, you can
[buy me a coffee](https://buymeacoffee.com/wilsonsamiano). Thank you!

## License and credits

Ember OS's own code (launcher, scripts, build setup) is licensed under
[GPL-3.0](LICENSE). It builds on:

- [ROCKNIX](https://github.com/ROCKNIX/distribution) (GPL-2.0): kernel patches, device
  trees, panel init data, U-Boot DRAM config and the joypad driver. The commit used is in
  `external/board/rg34xx/ROCKNIX_COMMIT`.
- [Buildroot](https://buildroot.org), [Linux](https://kernel.org),
  [RetroArch and the libretro cores](https://www.libretro.com) under their own licenses.
- RetroArch RGUI themes and wallpapers from
  [retroarch-assets](https://github.com/libretro/retroarch-assets) (CC BY 4.0), in
  `launcher/themes/retroarch/`.
- [Syncthing](https://syncthing.net) (MPL-2.0), [rclone](https://rclone.org) (MIT), [Moonlight Embedded](https://github.com/moonlight-stream/moonlight-embedded)
  (GPL-3.0), [FFmpeg](https://ffmpeg.org), libretro's [GLSL shaders](https://github.com/libretro/glsl-shaders)
  and cheat database.
- [PortMaster](https://portmaster.games) is downloaded on the device on request and is not
  part of Ember OS. Box art comes from
  [libretro-thumbnails](https://github.com/libretro-thumbnails); player counts come from
  [libretro-database](https://github.com/libretro/libretro-database).

Ember OS ships no games or BIOS files. Use your own legally made copies.
