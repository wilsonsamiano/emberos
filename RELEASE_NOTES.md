The first public **alpha** of EmberOS for the **Anbernic RG34XX** (not the RG34XX-SP yet).

### Fresh install
Write `emberos-rg34xx-*.img.xz` to a microSD card (8 GB or more) with Raspberry Pi Imager ("Use custom") or balenaEtcher. This erases the card. Put it in slot TF1 and power on. The rest of the card becomes the `ROMS` drive on first boot. Your Knulli, Batocera or muOS card works as it is in the second slot, art, videos and game info included.

### Updating
Already on EmberOS? Open **Settings › Update EmberOS** on the device, check for updates, and press A to install. Your games, saves and settings are kept. The `rg34xx.*` files are what the device downloads; you don't need them yourself.

### What's in it
- **30+ systems**: Game Boy/Color/Advance, NES, SNES, N64, DS, Virtual Boy, Mega Drive, Master System, Game Gear, SG-1000, Sega CD, 32X, Dreamcast, NAOMI, PlayStation, PSP, arcade (FBNeo and MAME 2003-Plus), Neo Geo, Neo Geo Pocket, PC Engine/CD, WonderSwan, Atari 2600/7800/Lynx, MSX, and Ports (PortMaster).
- **Your library**: box art, video previews, descriptions and play time from Knulli/Batocera/ES-DE/muOS cards. Plus Favorites, Recent, 2- and 3-4 Player lists, a daily **Discover** list, a **game switcher** (SELECT), and a game-footage screensaver.
- **Controls**: a per-console Controls page with remapping, the d-pad as the analog stick (N64/PSP/Dreamcast), the DS stylus on L2, and a false-diagonal d-pad filter.
- **In games**: screen filters, borders, whole-pixel scaling, fast-forward, rewind, cheats, RetroAchievements, netplay and multitaps.
- **Battery**: charge limit, a run-from-charger popup when plugged in, a battery history chart, Auto performance (maximum while plugged in), and auto power-off after a long sleep.
- **Extras**: themes (including all of RetroArch's), custom boot logo, 5 languages, a music player, Moonlight game streaming, Syncthing save sync, TV out over HDMI (experimental, picture only), and a companion web app for files, settings and updates.

### Known limits (alpha)
- Only tested on the RG34XX itself.
- HDMI carries the picture only; sound stays on the console.
- DS games that rely heavily on touch are awkward without a touchscreen.
- Some features were only tested on a PC so far. Please report anything odd in Issues.

Check `SHA256SUMS` to verify your downloads. If you enjoy EmberOS, you can [buy me a coffee](https://buymeacoffee.com/wilsonsamiano).
