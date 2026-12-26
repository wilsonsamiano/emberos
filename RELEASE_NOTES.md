**Ember OS 0.2.5, fourth test build**: Brightguard, a small online world with no server, a quicker start, both SD cards on your computer, updates without Wi-Fi, chapters and pictures for your videos, and fixes for the charge limit and crashing videos. This is a test release, and the stable release is still 0.2.4. You get test builds if you choose Settings › System › Update channel › Test. **On 0.2.4 or older there is no such setting yet, so Settings › System › Update Ember OS offers this test build too.** Website: https://wilsonsamiano.github.io/emberos/

### Which file is mine?
| Device | Card image | Status |
|---|---|---|
| Anbernic RG34XX | `emberos-rg34xx-*.img.xz` | Supported |
| Anbernic RG34XX-SP | `emberos-rg34xx-sp-*.img.xz` (newer screen: `emberos-rg34xx-sp-v2-panel-*.img.xz`) | Experimental |
| Anbernic RG35XX Plus | `emberos-rg35xx-plus-*.img.xz` | Experimental |
| Anbernic RG35XX H | `emberos-rg35xx-h-*.img.xz` | Experimental |
| Anbernic RG35XX SP | `emberos-rg35xx-sp-*.img.xz` | Experimental |
| Anbernic RG35XX 2024 | `emberos-rg35xx-2024-*.img.xz` | Experimental |
| Anbernic RG40XX H | `emberos-rg40xx-h-*.img.xz` (newer screen: `emberos-rg40xx-h-v2-panel-*.img.xz`) | Experimental |
| Anbernic RG40XX V | `emberos-rg40xx-v-*.img.xz` (newer screen: `emberos-rg40xx-v-v2-panel-*.img.xz`) | Experimental |
| Anbernic RG CubeXX | `emberos-rgcubexx-*.img.xz` | Experimental |
| Anbernic RG28XX | `emberos-rg28xx-*.img.xz` | Experimental |

**Experimental** means it should work but nobody has tried it on that device yet. Ember OS runs from the SD card, so if something's wrong, take the card out and your old system is untouched. Please tell us how it went in [Issues](https://github.com/wilsonsamiano/emberos/issues), with a photo of Settings › System › About if you can.

### Ember for Linux computers
`ember-desktop-*-linux-x86_64.tar.gz` is the same launcher for a Linux PC, with its emulators included. Unpack it and run `./install.sh`: it goes in your home folder and app menu, with no password needed. `Ember-*-x86_64.AppImage` is the same thing as a single file you can just run. Both need a distribution with glibc 2.36 or newer (Debian 12, Ubuntu 23.04, Fedora 37 and later, Arch). Cloud saves (Settings › Saves) keep the PC and the handheld in step, with everything needed included; Dropbox is the easiest sign-in. Syncing with a real handheld is still being tested. This is an early preview.

### New since the last test build (December 22)
- **Brightguard**, a new built-in game under Ports: a 2D online role-playing world for up to six, with no server and no account. One player's device holds the world, and others on the same network join in. Six jobs, a story in two chapters, three dungeons, fishing and crafting, trading, and a big bird to ride and fly. Play from above or in third person. It also runs on computers, and it updates itself over Wi-Fi without a new Ember OS. Everyone who plays together needs the same version. *Playing together hasn't been tried between real devices yet.*
- **Quicker start**: on the RG34XX, Ember's launcher now starts about 5 seconds sooner. This build also counts your games while the start-up animation plays, which should bring the first picture sooner; that part hasn't been timed on a handheld yet.
- **Both SD cards on your computer**: Settings › Network › Use the card on a computer shows the second card as a drive too. Your own files go in the `music`, `videos` and `photos` folders.
- **Update without Wi-Fi**: copy your device's `emberos-<device>-<version>.img.xz` into the `update` folder on a card, then open Settings › System › Update Ember OS. A file for another handheld, a damaged one or an older version is refused. It needs about 830 MB free. *Not tried on a handheld yet.*
- **Videos**: covers and pictures in the list, and chapters. Fixed a bug that turned some videos green, tore the picture and crashed Ember.
- **Videos & music in the companion app**: a tab of their own to upload, download and delete, on either card. The handheld stays awake while files arrive.
- **The charge limit holds** while the cards are on a computer, while asleep and while switched off. Switched off, 60% and 70% stop at about 80%.
- **PC controller**: M + B held for a second ends it whichever you press first, and M + START held for 3 seconds works too. It has connected to an iPad over Bluetooth; some phones and tablets don't pair yet.
- **Game info**: a download no longer stops partway when a picture's link has a space in it.
- **Support Ember OS** has its own row at the end of Settings.
- **Ember Flasher** is sharp and the right size on high-resolution screens, and from now on it updates itself. If you have an older one, download it once more. *Updating itself on Windows and macOS is untested.*

### New in test build 3 (December 22)
- **Use the handheld as a PC controller**: Settings › Controls › Use as a PC controller, with a USB-C cable or over Bluetooth. The computer sees an Xbox controller, and the D-pad can act as the left stick. To stop, hold M + B for a second.
- **Steam games for your handheld**: Ember on a Linux computer lists the games in your Steam library that have a PortMaster port for the RG34XX (261 known today), prepares the files from your own installed copy and sends them over Wi-Fi or to the card. The handheld needs PortMaster. Steam itself doesn't run on the handheld. *Not tried with a real Steam library or on a handheld yet.*
- **A save for every play session**: leave a game after a minute or more and that moment is kept as its own save, with its picture and date. Nothing is overwritten. They stay in X › Your saves until you delete them with Y.
- **New Home look**: everything fits on one screen. The main row is big square cards with the one you're on ringed and named below it. UP goes to Search in the top bar. DOWN goes to a row of round buttons (Calendar, Photos, Screenshots, Music, Videos, Clock) with Settings at its end.
- **Smoother menus**: covers load in the background, so Ports and the TV layout no longer stall while scrolling.
- **TV**: a widescreen picture on TVs whose details can't be read, and games centered. A game should now follow when you plug in or unplug the TV, and LG remotes get LG's own greeting; those two still need testing.
- **Controllers**: wired Xbox-type pads such as the Afterglow use Xbox buttons, and games see only the controllers Ember set up. NES Arkanoid is set to use a normal controller instead of its paddle.
- **Bastion**, a new built-in game: a 3D tower defense with 20 waves, four bosses and eight towers to build and upgrade.
- **The D-pad moves you in the N64 ports** on handhelds without sticks: Star Fox 64 (Starship), Ocarina of Time, Majora's Mask, Super Mario 64, Mario Kart 64, Banjo-Kazooie and Perfect Dark. Ember sets it up once, and changes you make in a game's Controls menu are kept.
- **BIOS files in the companion app**: it lists what each console needs. Get my BIOS looks through a folder or .zip of yours, recognises each file by its checksum and puts it in the right place under the right name. Ember only brings free replacements, never copyrighted BIOS files.
- **Pokemon ports**: Gen1Recomp's menus work with buttons and fit the screen, both ports start without waiting for the ROM search, and Pokemon Fulldex no longer draws a black world on the RG34XX.
- **Fast-forward** keeps its speed with achievements on (outside hardcore mode).

### Everything else new in 0.2.5
**Playing**
- **Ember's own in-game menu** on M: save and load with pictures, restart, controls, cheats, screenshot, manual and more. Choose its rows in Settings › Controls.
- **Save states you never lose**: every save is kept (up to 999), newest first, each with its picture, date and time. In-game saves are written to the card every 10 seconds.
- **Resume at start-up**: Settings › System › On start-up can go straight back into your last game.
- **23 more consoles**, including Commodore 64, Amiga, DOS, ZX Spectrum, Amstrad CPC, 3DO, Neo Geo CD, ColecoVision, Intellivision, Vectrex, PICO-8, Doom and Quake.
- **Achievements**: a page per game with badges, points and your progress. Achievements earned without Wi-Fi are kept and sent later (softcore). They also work for disc games renamed after dumping.
- **Manuals and maps**: hold M in a game to open them.
- **Upright arcade games** can be played with the handheld held sideways.
- **More built-in games**: Snake, and Emberling, a platformer with four worlds and 12 levels.
- **Pokemon ports**: Gen1Recomp (Red, Blue and Yellow) and Pokemon Fulldex (the DS and GBA games in widescreen), using your own games. No game is ever downloaded.

**Your library**
- **Player profiles**: each player has their own saves, favorites, recent games and play time.
- **Kid mode**: only the games you pick, for all kids or per kid, with nothing to change by accident.
- **Shelves and My shelf**: your library as a bookcase of game boxes, and a shelf of your own in any order.
- **Today's game** picks a game each day and keeps a streak per player. **Play stats** show what you play and when.
- **Screenshots gallery**, sort orders, folders in game lists, and any Home tile can be hidden.
- **Get themes & games**: new themes and free homebrew, downloaded on the device.
- **BIOS & game check**: which BIOS files are missing or bad, and which cartridge games don't match a good dump.
- **PortMaster has its own box**, and ports show their covers and can be checked for updates.

**Music and videos**
- **A full music player**: artists, albums, genres, playlists, gapless albums, volume leveling, a sleep timer, ratings and internet radio. Music can keep playing in games.
- **A video player** that carries on where you stopped.
- **Bluetooth headphones and speakers**, and USB-C sound adapters.

**Connected**
- **Send to another Ember**: games and saves straight from one device to another on the same Wi-Fi.
- **Network share**: reach the card from a computer (SMB or SFTP). It's off until you turn it on. Or **use the card on a computer** as a USB drive.
- **Play without a router**: the handheld makes its own Wi-Fi for Play together.
- **Updates on the device**: download and install from Settings, with smaller downloads when possible, and a Stable or Test channel.

**The device**
- **Low battery protection**: a warning, then Ember saves the game and turns off before the battery dies.
- **TV mode**: a layout for the couch, controllers join when the TV connects, and a picture size for TVs that cut off the edges.
- **Stick lights** on the RG40XX H, RG40XX V and RG CubeXX (not tried on one yet).
- **Faster start-up**, and performance chosen per console.
- **Easier to read and set up**: text size, fonts, colour filters, a setup wizard and first-time tips.
- **Device care**: check and repair the card, calibrate sticks, reset settings, and hold power to turn off.

### Known problems in this test build
- The TV's remote doesn't work on every TV.
- Charging through a USB-C dongle or hub doesn't work with every one. If yours doesn't charge, plug the charger straight into the handheld.
- Brightguard's speed on the RG34XX hasn't been measured since its newest changes. If the third-person view feels slow, choose Menu › View for the view from above.
- Save sync between a handheld and a computer is new and still being tested. Keep a copy of saves you care about.

### New in 0.2.4
- **Cloud saves**: a new Settings › Saves keeps your saves in Google Drive, Dropbox, OneDrive, pCloud or Box, synced when Ember starts and after each game. If the same save changed on two devices, the newer one wins and the other is kept beside it. Back up saves keeps dated copies, and Restore last backup brings them back (anything it replaces is kept too). Sign in once from Ember on your PC with the card as its games folder, or copy an `rclone.conf` to the card with the companion app. Save sync (Syncthing) moves to the same page. How it works: [CLOUD-SAVES.md](CLOUD-SAVES.md).
- **Play time and Most played**: Ember times every game it starts (sleep doesn't count). About this game shows the time, how often and when you last played, and a new Most played row on Home ranks your games. Play time another frontend recorded is added in.
- **Your own collections**: X › Collections on any game puts it in one of your collections or starts a new one. Each collection gets its own tile on Home. Rename with Y, delete with X twice.
- **Hide games**: X › Hide game takes a game out of every list, search and count. Settings › Library › Hidden games shows them again.
- **Faster fast-forward**: pick its speed in Settings › Controls › Fast-forward speed (2x, 3x, 4x, 6x or Max; 2x stays the default). In a game, SELECT + R2 steps through 2x, 3x, 4x, 6x, Max and off on every console, with the speed shown on screen.
- **Choose the emulator**: X › Emulator on a game picks which emulator (core) plays it; A makes it the default for the whole console. Only emulators this device can run are offered. Cores you put in the card's `cores` folder are used too.
- **Whole folders from the companion app**: drop or choose a folder (an album, a multi-disc game) and it arrives with its folders kept. Games in folders up to two levels down now show up, and the music player keeps an album's tracks in order.
- **Game info & art**: the rows now read "Download full game info" and "Free box art instead", and say which ScreenScraper account is used.
- The game options menu scrolls when it has more items than fit.

### New in 0.2.3
- **Four more handhelds** (experimental, above): the RG40XX H, RG40XX V, RG CubeXX and RG28XX. On the CubeXX's square screen Ember is drawn larger; on the RG28XX it's turned to fit the sideways screen (if it comes out upside down, put `90` in `ROMS/.ember/lcd_rotate`).
- **Screen fix for the experimental images**: the RG34XX-SP and RG35XX cards now carry their screen's settings. With 0.2.2 they most likely stayed black.
- **Decomp ports in Ports**: Ship of Harkinian, 2 Ship 2 Harkinian, Starship, Ghostship, Super Mario 64 Co-op DX, SpaghettiKart, Lighthouse and Perfect Dark are listed before they're installed. Press A and Ember installs the port from PortMaster and uses your own N64 game from the `n64` folder (never downloaded).
- **Rumble**: the built-in motor, or the Bluetooth or USB controller you're playing with, rumbles in games made with it (PlayStation DualShock, the N64 Rumble Pak with Memory Pak games spotted automatically, Dreamcast, GBA and Game Boy Color rumble carts, arcade, ports, Moonlight and the built-in games). Over 4,100 classic games get rumble added by watching the game's memory: nothing in the game changes, and RetroAchievements hardcore stays allowed. Choose On, added to more games / Only games with it / Off in Settings › Controls, the companion app, or per game (X › Rumble).
- **Full game info from ScreenScraper**: descriptions, screenshots, logos, fan art and videos for every game, matched by the game's checksum. Sign in with your free ScreenScraper account in Settings › Library › Game info & art, and pick small, full or no videos. Games another frontend already scraped are skipped, and the free box art download is still there.
- **Brightness on M + the volume rocker** (was M + up/down), so games keep the d-pad, L2 and R2.
- **Sleep that saves the battery**: the spare CPU cores switch off while asleep, and on battery Ember now turns off after 2 minutes asleep, saving your game's resume point (it starts up fast). Settings › Sleep › Turn off after sleeping gains 2 and 5 minutes; if you already picked a time, it's kept. While an alarm or timer waits on battery, Ember checks every half hour that the battery will last until it, and saves and turns off if it won't.
- **Wake with a Bluetooth controller**: with a controller paired, press its Home button and the device wakes up.
- **Battery history** from 8 hours to 90 days, on the device and in the companion app.
- **Fixes**: B on the on-screen keyboard closes it once the text is empty (handy on a TV remote); unplugging the charger no longer puts the device straight to sleep; players joining with their own controllers before a game is more reliable.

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
- Please report anything odd in Issues.

Check `SHA256SUMS` to verify your downloads. If you enjoy Ember OS, you can [buy me a coffee](https://buymeacoffee.com/wilsonsamiano).
