The first public **alpha** of EmberOS for the **Anbernic RG34XX** (not the RG34XX-SP yet).

### Fresh install
Write `emberos-rg34xx-*.img.xz` to a microSD card with Raspberry Pi Imager ("Use custom") or balenaEtcher. This erases the card. Then put it in slot TF1 and power on. The rest of the card becomes the `ROMS` drive on first boot. Your Knulli, Batocera or muOS card works as is in the second slot.

### Updating
Already on EmberOS? Open **Settings › Update EmberOS** on the device, check for updates, and press A to install. Your games, saves and settings are kept. The `rg34xx.*` files are what the device downloads; you don't need them yourself.

### What's in it
- A home screen with Favorites, Recent, 2 Players and 3-4 Players lists, plus box art
- Systems: Game Boy, Game Boy Color, Game Boy Advance, NES, SNES, Mega Drive, Master System, Game Gear, PlayStation (multi-disc games included) and Ports
- Ports via PortMaster (Settings › PortMaster), for decomp and PC games
- Themes, including all of RetroArch's RGUI themes and your own (see the README)
- Multiplayer with Bluetooth/USB pads and multitaps, and netplay online or on your Wi-Fi
- A d-pad false-diagonal filter
- Charge limit, run-from-charger mode and a battery history chart
- A companion web app for files, settings and updates, plus RetroAchievements

### Known limits (alpha)
- Only tested on the RG34XX itself.
- Ports depend on PortMaster's support for each game; some may not run.
- More systems (N64, DS, PSP, arcade...) are planned.

Check `SHA256SUMS` to verify your downloads.
