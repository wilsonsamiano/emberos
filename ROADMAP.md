# EmberOS roadmap

The goal: the first choice of OS for Allwinner H700 handhelds, and then the same
Ember on the TV, the PC and beyond. Ideas and votes are welcome in [Issues](../../issues).

## The next builds

Target months, not promises: a build ships when it's ready, and your reports
in Issues decide what moves up.

```mermaid
gantt
    title Ember OS: the next builds
    dateFormat YYYY-MM-DD
    axisFormat %b %Y
    section Handheld
    0.2.2 beta (looks and fixes)          :done, b022, 2026-12-01, 2026-12-11
    0.2.3 beta (rumble, sleep, BT wake)   :done, b023, 2026-12-08, 2026-12-12
    0.2.4 beta (cloud saves, play time)   :active, b024, 2026-12-13, 2026-12-21
    0.3 beta (every H700, fast boot)      :b03, 2027-01-04, 2027-03-15
    0.4 beta (play tracker, game info)    :b04, 2027-03-15, 2027-05-31
    TV mode (Kodi, TV remote)             :tv, 2027-05-01, 2027-07-31
    1.0 (stable)                          :milestone, v1, 2027-08-31, 0d
    section Ember on other devices
    Linux app preview                     :lin, 2026-12-07, 2027-02-15
    Windows and macOS apps                :win, 2027-09-01, 2027-12-15
    Android app, Ember OS for PCs         :and, 2028-01-01, 2028-06-30
```

### 0.2.4 beta: cloud saves and play time (December 2026)
- **Cloud saves**: Google Drive, Dropbox, OneDrive, pCloud or Box, synced at start-up and
  after each game, with dated backups and restore ([CLOUD-SAVES.md](CLOUD-SAVES.md)).
- **Play time and Most played**, **your own collections** and **hidden games**.
- **Choose the emulator** per game or per console, only from those the device can run.
- **Faster fast-forward**: up to 6x or Max, and SELECT + R2 steps through the speeds in a game.
- **Whole folders** from the companion app, and games found two folders down.

### 0.2.3 beta: rumble and sleep (released December 12, 2026)
- **RG40XX H/V, RG CubeXX and RG28XX** as experimental builds, and the screen fix for the other experimental images.
- **Decomp ports** (Ship of Harkinian, Starship, Perfect Dark...) installed from PortMaster with your own N64 game.
- **Full game info from ScreenScraper**: descriptions, screenshots, logos and videos.
- **Rumble** in games made with it, and added to over 4,100 classic games by watching
  their memory; on, only games with it, or off, globally or per game.
- **Brightness** on M + the volume rocker, so games keep the d-pad, L2 and R2.
- **Sleep**: spare CPU cores off, turns off after 2 minutes asleep on battery by default,
  a battery check while an alarm waits, and a paired Bluetooth controller's Home button
  wakes the device.
- **Battery history** from 8 hours to 90 days.

### 0.2.2 beta: looks and fixes (released December 11, 2026)
- **Styles**: Flat, **Glass** (frosted panels over a blurred wallpaper) and **Gloss**
  (shaded, shiny panels with a glow; black and orange with the Ember theme).
- **Sharper on a TV**: text and shapes drawn for 720p, not stretched from the handheld's screen.
- **Calmer games**: fewer RetroArch messages when a game starts, the rest in one place in
  the theme's colours.
- **Volume buttons**: 5% a press, and a tap is always one step (holding repeats after 0.4 s);
  in games the volume shows at once and follows the button.
- **Fixes**: battery percentage from the voltage (no more drifting), a hardware watchdog
  and a diagnostic log for freezes, brightness never stuck at 0, the charge limit after
  a restart, Honey Ace's playfield, the delete warning no longer covering the menu, the Update screen forgetting an update
  that was ready to install, and
  RetroArch's frame-style themes (Game Boy, MageBoy, Space Invaders...) behind the boxes.

### Linux app preview (December 2026 to February 2027)
The launcher on a Linux PC, with its own RetroArch, at up to 4K. Before the first
public preview: one package that runs on common distributions (AppImage), real games
and controllers, and the newer-console emulators tried with real games. Then PC
games (Steam, GOG, Heroic) and streaming tiles.

### 0.3 beta: every H700 handheld (January to March 2027)
The "Next" list below: the experimental handhelds confirmed by owners and the rest
added (RG40XX, RG28XX, RG CubeXX), one card for all of them, start-up under 10
seconds, a card writer and the Knulli/muOS import in the welcome.

### 0.4 beta: what people love elsewhere (March to May 2027)
The "Then" list below that is still open: richer game info and search, muOS themes,
Bluetooth headphones and "hours left" (play time and cloud saves came early, in 0.2.4).

### TV mode (May to July 2027)
Kodi as a mode you switch into, your TV's remote over HDMI-CEC, Bluetooth remotes,
and smooth 1080p video.

### 1.0 (summer 2027)
When the handhelds in the list are confirmed, updates have been smooth for a few
releases, and nothing serious is open in Issues.

### After 1.0
Windows and macOS apps (late 2027), then the Android app and Ember OS for PCs (2028).

## Next: what decides whether people pick EmberOS
- [ ] **Every H700 device**: RG35XX (original, Plus, H, SP, 2024), RG40XX H/V,
      RG28XX, RG34XX-SP (lid sleep, analog sticks), RG CubeXX. One image that
      finds out which device it is running on. Started in 0.2.1: experimental builds
      for the RG34XX-SP, RG35XX Plus, H, SP and 2024, waiting for owners' reports.
- [ ] **Very fast boot**: measure it and aim for under 10 seconds from power-on
      to the home screen.
- [ ] **Easy install**: a one-click card writer for Windows/macOS/Linux, a first-boot
      setup wizard (language, Wi-Fi, time zone, import from a Knulli/muOS card),
      and a website with guides.
- [ ] **Tuned defaults for every system**: the best core options for this chip, a
      choice of emulator per system and per game, and presets for N64, PSP and Dreamcast.

## Then: the features people love elsewhere
- [x] **Play activity tracker**: time played per game, most-played lists.
- [ ] **Richer game info**: our own ScreenScraper downloads (descriptions and videos for
      games no other OS scraped yet), game search, A-Z jump, genre and decade lists.
      Done: hiding games and custom collections.
- [ ] **muOS theme compatibility**: use themes from the biggest theme community.
- [x] **Cloud save backup** (Google Drive, Dropbox, OneDrive via rclone) next to Syncthing,
      and save sync through the cloud between the handheld, PC and Android ([CLOUD-SAVES.md](CLOUD-SAVES.md)).
- [ ] **Bluetooth headphones**, and a battery "hours left" estimate.

## Ember on portable gaming handhelds
Ember is meant for three kinds of portable gaming handhelds:
1. **Bootable OS (ARM Linux / Buildroot)**:
   - **Allwinner H700 Handhelds**: Anbernic RG34XX, RG34XX-SP, RG35XX Plus, RG35XX H, RG35XX SP, RG35XX 2024, RG28XX, RG40XX H, RG40XX V, and RG CubeXX.
   - **Rockchip RK3566 Handhelds**: Anbernic RG353 series (RG353P, RG353V, RG353M), Powkiddy (RGB30, RK2023, x55).
2. **Android app (planned, not working yet)**, for Retroid Pocket, AYN Odin and Portal, and
   Anbernic Android handhelds (RG556, RG Cube, RG405M, RG405V). Started: an outline of the
   project in `android/`. It doesn't build yet (SDL for Android and the app's icons are
   missing), can't start games (it needs to hand them to RetroArch for Android), can't find
   ROMs on the SD card, and has no way out to other Android apps. See "Android app" below.
3. **PC Handhelds (x86-64 Linux)**:
   - **Steam Deck, ASUS ROG Ally, Lenovo Legion Go, AYN Loki**: Runs as a native desktop application in Game Mode via `tools/steamdeck-install.sh` (adds itself to Steam with its artwork) or portable bundle; a Flatpak for Flathub is in `flatpak/`. Finds EmuDeck's and RetroDECK's games and Flatpak emulators, and installs missing emulators' Flatpaks.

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
2. [ ] **Windows and macOS apps** (started: `launcher/src/platform.h`): replace what is Linux-only (starting programs, the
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

## Done in the betas
TV out with sound and a widescreen layout; Bluetooth and USB controllers as player 1;
start-up animation and welcome; settings in sections; genres; deleting games; a
better screensaver; picture size; status icons; experimental builds for five more
H700 handhelds with lid sleep and analog sticks; updates that know your device.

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
