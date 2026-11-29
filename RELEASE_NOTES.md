The first **beta** of **Ember OS** for the **Anbernic RG34XX**: a small, fast retro-gaming OS with its own launcher. Website and press kit: https://wilsonsamiano.github.io/emberos/

### Fresh install
Write `emberos-rg34xx-*.img.xz` to a microSD card (8 GB or more) with Raspberry Pi Imager ("Use custom") or balenaEtcher. This erases the card. Put it in slot TF1 and power on. The rest of the card becomes the `ROMS` drive on first boot. Your Knulli, Batocera or muOS card works as it is in the second slot, art, videos and game info included.

### Updating
Already on Ember OS? Open **Settings › System › Update Ember OS**, check for updates, and press A to install. Your games, saves and settings are kept. The `rg34xx.*` files are what the device downloads; you don't need them yourself.

### New since the alpha
- **TV out with sound**: HDMI now carries the sound too, and widescreen TVs get a widescreen picture. The launcher is laid out wide, games keep their shape, PSP fills the screen, and N64 and Dreamcast switch on their widescreen modes.
- **Bluetooth and USB controllers as player 1**, alongside the built-in controls. Xbox, PlayStation and Switch pads work by their labels (A or Cross confirms), and the on-screen hints use that pad's button names. In multiplayer games on the built-in screen they're players 2 to 5 (Settings › Controls › Other controllers).
- **Start-up animation and a welcome** that sets up language, Wi-Fi and a controller, with sounds (Settings › Sound › Start-up sound).
- **Settings in sections**: Network, Display, Sound, Controls, Library, Battery & power, System.
- **Genres**: games grouped by kind across every console (switch it on in Settings › Library › Home screen).
- **Delete a game** (X on a game): its files, saves, box art and video.
- **Screensaver**: videos play once at normal speed with sound, no repeats, and you choose what it shows (any game, picked for you, or new to you).
- **Picture size**: original shape, whole pixels, or stretched to fill the screen.
- **Status icons** for Wi-Fi, Bluetooth and the battery; smoother menus with small animations.
- **Battery**: the charge limit is also set in the charging chip, so it holds while the device is off.
- **Fixes**: PortMaster and ports that bring their own graphics libraries start again; Wi-Fi no longer drops off when the device is idle; fast-forward keeps the music's pitch; and many smaller ones.

### Known limits (beta)
- Only tested on the RG34XX itself. More H700 handhelds are planned as experimental builds.
- PSP saves aren't removed when you delete a PSP game.
- Video files can't be played on their own yet (coming next).
- Please report anything odd in Issues.

Check `SHA256SUMS` to verify your downloads. If you enjoy Ember OS, you can [buy me a coffee](https://buymeacoffee.com/wilsonsamiano).
