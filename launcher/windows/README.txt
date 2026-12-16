Ember for Windows - EARLY TEST BUILD
====================================

This build has not been tried on a real Windows PC yet. Please report what
works and what doesn't.

Start it: run bin\ember.exe (Windows 10 or 11, 64-bit).

Your games: Documents\Ember, one folder per console (gb, snes, ps2, ...).
Ember makes the folders the first time it starts. To use another folder,
start it once with:   ember.exe --roms D:\Games

Emulators
- Older consoles play through RetroArch, which comes with Ember in
  lib\ember (Ember's own build, with its cores in lib\ember\cores). With
  it, SELECT + R2 steps through fast-forward speeds during a game. Delete
  lib\ember\retroarch.exe to use a RetroArch installed from retroarch.com
  instead (fast-forward is then on/off only).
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
