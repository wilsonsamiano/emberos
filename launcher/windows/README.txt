Ember for Windows - EARLY TEST BUILD
====================================

This build has not been tried on a real Windows PC yet. Please report what
works and what doesn't.

Start it: run bin\ember.exe (Windows 10 or 11, 64-bit).

Your games: Documents\Ember, one folder per console (gb, snes, ps2, ...).
Ember makes the folders the first time it starts. To use another folder,
start it once with:   ember.exe --roms D:\Games

Emulators
- Older consoles play through RetroArch. Install it from retroarch.com,
  or unzip it into lib\ember beside this file (lib\ember\retroarch.exe,
  cores in lib\ember\cores).
- Newer consoles use their own emulator (Dolphin, PCSX2, xemu, Azahar,
  Cemu, Xenia, Vita3K, RPCS3, shadPS4). Ember finds them in Program Files,
  in %LOCALAPPDATA%\Programs, or in the "emulators" folder of your games
  (a portable copy unzipped there works too). Settings > Library >
  Emulators shows what was found.
- Hold START + SELECT for a second to close an emulator and return.

Ember's own settings and logs: %APPDATA%\Ember (logs\ has one file per
emulator, and retroarch.log).

Not on Windows yet: the picture/video index from other frontends,
ScreenScraper game info, Ports, the phone Remote page.
