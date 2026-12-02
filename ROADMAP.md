# EmberOS roadmap

The goal: the first choice of OS for Allwinner H700 handhelds. Ideas and
votes are welcome in [Issues](../../issues).

## Next: what decides whether people pick EmberOS
- [ ] **Every H700 device**: RG35XX (original, Plus, H, SP, 2024), RG40XX H/V,
      RG28XX, RG34XX-SP (lid sleep, analog sticks), RG CubeXX. One image that
      finds out which device it is running on.
- [ ] **Very fast boot**: measure it and aim for under 10 seconds from power-on
      to the home screen.
- [ ] **Easy install**: a one-click card writer for Windows/macOS/Linux, a first-boot
      setup wizard (language, Wi-Fi, time zone, import from a Knulli/muOS card),
      and a website with guides.
- [ ] **Tuned defaults for every system**: the best core options for this chip, a
      choice of emulator per system and per game, and presets for N64, PSP and Dreamcast.

## Then: the features people love elsewhere
- [ ] **Play activity tracker**: time played per game, most-played lists.
- [ ] **Richer game info**: our own ScreenScraper downloads (descriptions and videos for
      games no other OS scraped yet), game search, A-Z jump, hiding games, custom
      collections, genre and decade lists.
- [ ] **muOS theme compatibility**: use themes from the biggest theme community.
- [ ] **Cloud save backup** (Google Drive, Dropbox via rclone) next to Syncthing.
- [ ] **Bluetooth headphones**, and a battery "hours left" estimate.

## Ember beyond the handheld
In this order; each step reuses the one before:
1. [ ] **Linux app** (started: `make launcher`): the launcher in a window or full screen,
       with its own RetroArch and emulators built in (`tools/desktop-emulators.sh`). Left: try
       it with real controllers and games, and one package that runs on common distributions.
       - [x] **Sharp on big screens** (up to 4K): text, shapes, icons and box art drawn at
             the screen's resolution; weaker graphics get 1440p's detail, and less again if
             drawing turns out slow. On a TV the handheld matches 720p.
       - [ ] **Newer consoles** (GameCube to PS4), each played by its own emulator
             (`launcher/emulators.cfg`): Dolphin (GameCube), Azahar and PCSX2 start, with a first
             controller setup for each; better PlayStation, DS and SNES cores are built, and
             N64 has its fast recompiler. Left: real games and controllers, the other
             emulators, a newer MAME.
             Not planned: Switch emulators, keys, BIOS files or games. PS5, Xbox One and
             newer have no usable emulator.
       - [ ] **PC games**: Steam, GOG, Epic, Amazon (Heroic), and programs added by hand.
       - [ ] **Streaming tiles** (YouTube, Netflix...) that open in the browser.
2. [ ] **Windows and macOS apps**: replace what is Linux-only (starting programs, the
       shell helpers for box art and player counts), and installers.
3. [ ] **Android app**: touch, Android's storage rules, games through RetroArch for Android.
4. [ ] **Ember OS for PCs** (x86-64): boots from a USB stick and runs as the operating
       system, like Batocera.

## TV mode
For playing and watching on a TV over HDMI:
- [ ] **Kodi** as a "TV mode" you switch into (not running alongside the launcher, as there
      is only 1 GB of RAM). It's set up for YouTube, Twitch, Jellyfin, Plex and your own videos.
- [ ] **TV remote control over HDMI-CEC**: your TV's remote drives the launcher and Kodi.
- [ ] **Bluetooth remotes, air mice and keyboards** in the launcher (arrows, OK, Back, Home).
      Fire TV remotes generally only pair with Fire TV devices, so they aren't a target.
- [x] **HDMI sound**.
- [ ] **Hardware video decoding** (the H700's video engine) for smooth 1080p.
- Not planned: Netflix, Disney+ and Prime Video. They need DRM that only works unofficially
  and unreliably on ARM Linux.

## Then: things only EmberOS has
- [ ] **Recompiled games** (Gen1Recomp and others) installed from the menu.
- [ ] **Experimental GameCube** for the lighter games, clearly labelled.
- [ ] **Accessibility**: bigger text, high-contrast modes.

## Also open
- [ ] Number and plural text in the translations ("2 games").

## Done in the alpha
Launcher with favorites/recent/2-player lists and game switcher; 30+ systems;
themes (incl. RetroArch's), boot logo, 5 languages; screen filters, borders,
whole-pixel scaling; fast-forward, rewind, cheats; multiplayer, multitaps and
netplay; PortMaster ports; Moonlight streaming; HDMI picture; d-pad filter;
charge limit, charger popup with run-from-charger, battery history, performance
modes, auto power-off; Syncthing save sync; music player; companion web app;
Wi-Fi updates; media from Knulli/Batocera/ES-DE/muOS (art, videos, descriptions),
video previews, About this game, Discover, game-footage screensaver; per-console
Controls pages with remapping, d-pad as analog stick, DS stylus on L2; Auto
performance (maximum while plugged in).
