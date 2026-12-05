**Ember OS 0.2.2 beta**: multiplayer with your own controllers, Play together on Wi-Fi, your TV's remote, Clock, Calendar & Photos, new views and styles, and five games built in. Website: https://wilsonsamiano.github.io/emberos/

### Which file is mine?
| Device | Card image | Status |
|---|---|---|
| Anbernic RG34XX | `emberos-rg34xx-*.img.xz` | Supported |
| Anbernic RG34XX-SP | `emberos-rg34xx-sp-*.img.xz` (newer screen: `emberos-rg34xx-sp-v2-panel-*.img.xz`) | Experimental |
| Anbernic RG35XX Plus | `emberos-rg35xx-plus-*.img.xz` | Experimental |
| Anbernic RG35XX H | `emberos-rg35xx-h-*.img.xz` | Experimental |
| Anbernic RG35XX SP | `emberos-rg35xx-sp-*.img.xz` | Experimental |
| Anbernic RG35XX 2024 | `emberos-rg35xx-2024-*.img.xz` | Experimental |

**Experimental** means it should work but nobody has tried it on that device yet. Ember OS runs from the SD card, so if something's wrong, take the card out and your old system is untouched. Please tell us how it went in [Issues](https://github.com/wilsonsamiano/emberos/issues), with a photo of Settings › System › About if you can.

### New in 0.2.2
- **Who's playing?** Before a game for two or more, each connected Bluetooth or USB controller joins as its own player, up to four, on the built-in screen or a TV.
- **Play together on Wi-Fi**: host a game and every other Ember device on the same Wi-Fi shows a Play together tile on Home. One press joins.
- **Your TV's remote** over HDMI-CEC: arrows, OK, Back and Play drive Ember, and plugging in wakes the TV and switches its input. Tested with Samsung (Anynet+).
- **Clock, Calendar & Photos**: world clock, alarms that wake the device and start quietly, a timer and stopwatch, a family calendar that can follow Google or Apple calendars, and a photo frame.
- **Grid and Box art views** for game lists, with video previews in the grid.
- **Glass and Gloss styles**, and a theme maker in the companion app.
- **Games built in** under Ports: Apotris, Honey Ace, Aetherwake, Felt Solitaire and Tic Tac Toe.
- **Night light**: warmer colours in Ember and in games, on a schedule if you like.
- **Steadier**: battery percentage that no longer drifts, the clock (and battery history) kept after a restart, volume in even 5% steps, Xbox triggers and Menu button over Bluetooth, the screen lighting up after sleep, box art that stays after a game, a freeze watchdog and private problem reports. Clock, Calendar and Photos speak all five languages.

### New in 0.2.1
- **More handhelds** (above): 640×480 screens, analog sticks on the RG35XX H and RG34XX-SP, and on the clamshell models closing the lid sleeps and opening it wakes.
- **Updates know your device**: each handheld downloads its own boot files online.
- **Battery icon** in the status bar; the support and About pages no longer cut text off.

---

From the first **beta** of **Ember OS** for the **Anbernic RG34XX**: a small, fast retro-gaming OS with its own launcher. Website and press kit: https://wilsonsamiano.github.io/emberos/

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
