# Ember for Android (first version, untested on devices)

The same launcher as the handhelds and the computer app (`launcher/src/main.c`,
C and SDL2), as an Android app. Games start in emulator apps you install
yourself: RetroArch for most consoles, PPSSPP for PSP, Dolphin for GameCube and
Wii. It is a sideloaded APK, not on the Play Store.

## Installing

1. Download the APK from the latest "Android build" run on GitHub (Actions >
   Android build > the run > Artifacts > `ember-android`, a zip with the APK).
2. Copy it to the phone or tablet and open it. Android asks to allow installing
   apps from that source (Files, Chrome...): allow it.
3. Install RetroArch from the Play Store (or retroarch.com, the "aarch64"
   version), open it once, and download the cores you need
   (Main Menu > Load Core > Download a Core). PPSSPP and Dolphin are optional.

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
  controller database); A opens, B goes back.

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

## Which emulator starts which game

`emulators-android.cfg`. RetroArch gets the core named in `systems.cfg`
(`gambatte` becomes `/data/data/<RetroArch>/cores/gambatte_libretro_android.so`).
To use another app or fix a line, put your own `emulators-android.cfg` in your
games folder; its lines win.

## Not tested on a real device

Everything here was written and compiled without a phone or tablet:
nothing has run on the Onn Core Tablet 8.1" or the Moto G Play 2024 yet.
In particular, unverified:

- The APK starting at all, and the launcher's layout on a 20:9 phone screen.
- RetroArch starting with the game (the extras follow what other Android
  launchers send). Core names that differ on Android may be missing from
  `emulators-android.cfg` (only `mupen64plus_next` is mapped).
- PPSSPP and Dolphin opening the game from a `content://` address; the
  NetherSX2 (PS2) and Azahar (3DS) lines are guesses.
- Touch: swipe distances and long-press timing may feel wrong.
- Bluetooth controllers: button layout and whether B also triggers Android's back.
- Coming back to Ember after a game (it should be where you left it).

Not there yet: netplay, box art downloads, music player, video previews, the
companion app, Ember's own built-in games, PortMaster ports, RetroArch
settings from Ember (shaders, rewind, fast-forward keys). Those run as
separate Linux programs or go through RetroArch's command line, which Android
doesn't have.
