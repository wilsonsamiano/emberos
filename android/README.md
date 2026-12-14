# Ember for Android (first version, untested on devices)

The same launcher as the handhelds and the computer app (`launcher/src/main.c`,
C and SDL2), as an Android app. It is a sideloaded APK, not on the Play Store.

Consoles play **inside Ember**, with no other app. Ember's own player
(`launcher/src/play.h`) runs the same emulator cores RetroArch uses; each one
is downloaded from libretro's build server the first time you play that
console (needs internet once).

Heavier consoles are only shown on devices that can run them. Ember rates the
device when it starts (`DeviceTier.java`: OpenGL ES version, memory, fastest
processor core) and leaves out what is above it:

| Tier | Needs (GUESS, not yet measured) | Adds |
|---|---|---|
| 0 | anything | Game Boy/Color/Advance, NES, SNES, Sega 8/16-bit, PlayStation, PC Engine, Neo Geo Pocket, WonderSwan, Atari, Lynx, MSX, arcade |
| 1 | GLES 3.0, 2.5 GB, 1.8 GHz | N64, DS, PSP |
| 2 | GLES 3.1, 3.5 GB, 2.2 GHz | Dreamcast / NAOMI |
| 3 | GLES 3.2, 6 GB, 2.8 GHz | GameCube, Wii, PS2, 3DS |

The Moto G Play 2024 (Snapdragon 680, 4 GB) should come out as tier 2.

Where libretro has no core for Android (PS2 and 3DS most likely; GameCube/Wii
maybe), the game goes to an emulator app instead: NetherSX2, Azahar or
Dolphin, if installed (`emulators-android.cfg`). Those consoles still only
show on tier 3 devices.

## Installing

1. Download the APK from the latest "Android build" run on GitHub (Actions >
   Android build > the run > Artifacts > `ember-android`, a zip with the APK).
2. Copy it to the phone or tablet and open it. Android asks to allow installing
   apps from that source (Files, Chrome...): allow it.
3. Nothing else is needed. Only for PS2 and 3DS (and GameCube/Wii if libretro
   has no Android core for them) on a strong device: NetherSX2, Azahar or Dolphin.

On first start Ember asks for:

- **All files access.** RetroArch for Android only takes games as file paths,
  so Ember needs to read your games folder as plain files.
- **Your games folder**, picked with Android's folder picker: one folder per
  console in it (`gba`, `snes`, `psx`, `psp`, `gc`...), like the handhelds'
  ROMS card. An empty folder gets them made. "Use Internal storage/ROMs" makes
  that folder instead. An SD card works too.

Change either later in Settings > Library > Games folder & emulators.

## Controls

- **Touch:** tap to select and open, swipe up/down/sideways to move, hold for a
  game's options. Android's back button or gesture goes back.
- **Bluetooth and USB controllers** work as on the computer app (SDL's
  controller database); A opens, B goes back. In games, up to four.
- **In a game:** buttons on the screen while you touch it (they hide when a
  controller is used). Pause menu (save state, load state, restart, quit):
  the || button at the top, the controller's Home button, SELECT + START, or
  Android's back. Leaving a game keeps your place, and the next start goes
  back there. Saves and states are in your games folder, in
  `saves/<console>/`, named as RetroArch names them; BIOS files go in `bios/`.

## How it is built

- `app/src/main/cpp/CMakeLists.txt` builds `main.c` with `-DEMBER_DESKTOP`
  (the computer app's code paths) plus SDL2, SDL2_image and SDL2_ttf from
  their sources. `get-sdl.sh` downloads those into `android/sdl`.
- `launcher/src/android.h` is the Android part of the launcher: it hands games
  to the Java side, turns touches into clicks and swipes, and picks up a newly
  chosen games folder.
- `app/src/main/java/org/emberos/launcher/`: `SetupActivity` (first screen),
  `EmberActivity` (SDL's activity running the launcher), `Emulators` (which
  app, which intent, from `emulators-android.cfg`), `FolderPicker`, `EmberFiles`.
- `prepare-assets.sh` puts the launcher's pictures, themes, sounds and
  `systems.cfg` into the APK; the app copies them to its own files on first
  start after each update.

To build it yourself: Android SDK with platform 35 and NDK 27, JDK 17,
Gradle 8.11, then

    android/get-sdl.sh
    gradle -p android assembleRelease

CI does the same (`.github/workflows/android.yml`).

## Ember's own player

`launcher/src/play.h`: a small libretro frontend inside the launcher (picture,
sound, controllers, keyboard, touch controls, the DS touch screen, .srm
saves, save states, resume, .zip games). Cores that draw with OpenGL ES (N64,
PSP, Dreamcast, GameCube) get a GL context of their own and a framebuffer;
each frame is read back into SDL's texture, which costs a little speed but
keeps Ember's menus and touch buttons drawn as usual. `PL_CORES` lists which
cores each console tries. Cores are stored in the app's own files
(`<files>/cores`, `Cores.java`). `EMBER_PLAY=0` turns the player off.

It was tested on Linux (Xvfb, Mesa) with two small test cores of our own, one
drawn in software and one with OpenGL (desktop GL and a GLES 2 context): menus,
saves, states, resume, .zip games, picture orientation and the touch buttons'
drawing. Building real cores
wasn't possible in that session, so no real core has run in it yet. To try it
in the Linux app:

    make -C launcher ember-desktop CFLAGS="-O2 -DEMBER_PLAY" LDLIBS=-lz
    EMBER_PLAY=1 EMBER_PLAY_CORES=<folder with *_libretro.so> launcher/ember-desktop

## Which emulator app starts which game

`emulators-android.cfg`. RetroArch gets the core named in `systems.cfg`
(`gambatte` becomes `/data/data/<RetroArch>/cores/gambatte_libretro_android.so`).
To use another app or fix a line, put your own `emulators-android.cfg` in your
games folder; its lines win.

## Features shared with the desktop app

These came from the desktop branch (PRs 24, 25 and 26, merged into this
branch; they are not on `desktop-launcher` yet, so merging this PR brings them
along):

- Per-game emulator choice (Game menu, "Emulator"): pick another libretro
  core for one game. On Android every core counts as installed because Ember
  downloads it on first use; heavy cores follow the device tier.
- Play time: counted by Ember's player while a game runs. For games handed to
  another app (RetroArch, PPSSPP...), Ember counts the time until you come
  back, up to 12 hours, so leaving the app in the background adds to it.
- Collections and hidden games (Game menu; Settings > Library > Hidden games).
- Cloud saves (Settings > Saves): rclone is packaged inside the APK for
  arm64 phones and tablets only (both of Wilson's devices are arm64). Setting
  up a remote needs `rclone config` on a computer; copy its rclone.conf to
  `<games folder>/rclone.conf` or `Download/rclone.conf` (see CLOUD-SAVES.md).

Not on Android: box art scraping, the companion web app, Ports.

## Not tested on a real device

Everything here was written and compiled without a phone or tablet:
nothing has run on the Onn Core Tablet 8.1" or the Moto G Play 2024 yet.
In particular, unverified:

- The APK starting at all, and the launcher's layout on a 20:9 phone screen.
- The device tiers: whether the limits fit (the Onn tablet's and the Moto's
  tier show in Android's log as "ember: ... tier N").
- Which heavy cores exist on libretro's server for Android (dolphin, play,
  azahar/citra), and whether N64/PSP/Dreamcast run at full speed with the
  frame read-back.
- Ember's player with real cores (gambatte, mgba, snes9x2010, pcsx_rearmed...):
  speed on the Moto G Play, sound timing, each core's options left at their
  defaults (`<files>/ember/core-options/<core>.opt` can change them).
- Downloading cores from buildbot.libretro.com on the device.
- The touch buttons with real fingers (size, placement on a 20:9 phone).
- RetroArch starting with the game (the extras follow what other Android
  launchers send). Core names that differ on Android may be missing from
  `emulators-android.cfg` (only `mupen64plus_next` is mapped).
- PPSSPP and Dolphin opening the game from a `content://` address; the
  NetherSX2 (PS2) and Azahar (3DS) lines are guesses.
- Touch: swipe distances and long-press timing may feel wrong.
- Bluetooth controllers: button layout and whether B also triggers Android's back.
- Coming back to Ember after a game (it should be where you left it).
- Cloud saves with rclone on Android (the binary is run from the APK's
  native library folder), and play time for games in other apps.

Not there yet: netplay, box art downloads, music player, video previews, the
companion app, Ember's own built-in games, PortMaster ports, RetroArch
settings from Ember (shaders, rewind, fast-forward keys). Those run as
separate Linux programs or go through RetroArch's command line, which Android
doesn't have.
