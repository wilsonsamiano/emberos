# Ember as a Flatpak

SteamOS and Bazzite can't install programs into the system, so apps come as
Flatpaks (Discover on SteamOS, Bazaar on Bazzite). This folder builds Ember as
one, aimed at Flathub. App ID: `io.github.wilsonsamiano.emberos` (Flathub wants
`io.github.<user>.<repository>` for apps hosted on GitHub).

## Build and try it

```sh
flatpak install --user flathub org.freedesktop.Sdk//25.08
flatpak-builder --user --install --force-clean build-dir flatpak/io.github.wilsonsamiano.emberos.yml
flatpak run io.github.wilsonsamiano.emberos
```

Or take `ember.flatpak` from the Flatpak workflow's artifacts on GitHub and
`flatpak install --user ember.flatpak`. Then, with Steam closed (or
`--restart-steam`), add it to Steam for Game Mode:

```sh
flatpak run --command=ember-steam-shortcut io.github.wilsonsamiano.emberos
```

## How it works inside the sandbox

The emulators, RetroArch and Steam are the computer's, not Ember's: when Ember
runs in a Flatpak (it sees `/.flatpak-info`) it looks for them and starts
them with `flatpak-spawn --host` (`launcher/src/desktop.h`). Emulators that
are Flatpaks themselves get `--filesystem` for the game's folder, the BIOS
folder and, for RetroArch, Ember's settings. This Flatpak brings no RetroArch
or cores of its own: the RetroArch Flatpak (`org.libretro.RetroArch`) or the
system's is used, and Settings > Library > Emulators installs the other
emulators' Flatpaks from Flathub for this user.

## Permissions, and why (Flathub's reviewers ask)

| Permission | For |
|---|---|
| `--talk-name=org.freedesktop.Flatpak` | starting emulators, RetroArch and Steam on the computer; a launcher can't work without it |
| `--filesystem=home` | the games folder, and the libraries of Steam, Heroic, GOG, EmuDeck and RetroDECK |
| `--filesystem=/run/media`, `/media` | games on SD cards and other drives (the Steam Deck's card is in /run/media) |
| `--filesystem=host-os:ro` | RetroArch cores installed with the system (/usr/lib/libretro) |
| `~/.var/app/...` (read only) | RetroArch's cores, RetroDECK's and Heroic's settings, the Steam Flatpak's library |
| `~/.var/app/<emulator>/config/...:create` | the controller setup Ember writes for Dolphin, PCSX2 and Azahar the first time (only files that don't exist) |
| `--device=all` | controllers and their rumble |
| `--share=network` | box art, netplay |

## Before sending it to Flathub

- A git source in place of `type: dir` (the release tag and its commit).
- Screenshots in the metainfo (`<screenshots>`, pictures hosted on GitHub or the website); Flathub requires them.
- Each release in `<releases>` of the metainfo.
- Submit by pull request to github.com/flathub/flathub (branch `new-pr`), as their docs say.

## Not in the Flatpak yet

- Music and video previews need the `ffmpeg` program, which the runtime doesn't have.
- The QR code for the companion app (libqrencode isn't in the runtime).
