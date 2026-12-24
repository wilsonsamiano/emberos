# Ember OS test checklist

A manual pass on real hardware before each release. Copy the parts you're testing
into the release's tracking issue, tick what passes, and file an issue for each
failure with a problem report attached (Settings › System › Problem report, or
`ember-diag report` over `make ssh`).

Write down for each run: build version, device (`ember-device name`), card size,
and the controllers and TV used.

Sections are in priority order. Before a release, do at least sections 1–4.

---

## 1. Before committing: in-game controller pairing (M + Y)

- [ ] In a 2-player game with Bluetooth **off**: M + Y says "Turning on Bluetooth...", then
      "Looking for controllers".
- [ ] With a controller in pairing mode: "Pairing <name>...", then "<name> is ready to play",
      and it joins as **player 2** without restarting the game.
- [ ] With no controller in pairing mode: after about 30 s, "No controller found..." and the game is unaffected.
- [ ] Pressing M + Y twice quickly starts only one search (`/run/ember-bt-autopair` lock).
- [ ] M + Y in the launcher (not in a game) does nothing.
- [ ] Pairing fails once (controller leaves pairing mode): "Couldn't pair... still looking"
      and the search continues.
- [ ] The paired controller reconnects by itself after a reboot.
- [ ] **Who's playing?** opens for every 2+ player game, including with only the
      built-in controls connected.
- [ ] On Who's playing?, START starts the game (it doesn't open the power menu).
- [ ] Y on Who's playing? pairs a controller.
- [ ] A 2-player game played alone with the built-in controls: the built-in controls are player 1
      and everything works.
- [ ] A 1-player game with an external controller: the controller is still player 1
      alongside the built-in controls (not separated).
- [ ] Settings › Controls › Controllers & players on "Always player 1": no Who's playing?,
      and pads are not separated. On "Player 2 and up": separated even in 1-player games.

## 2. Updates

- [ ] Update from the previous release to this one over Wi-Fi (Settings › Update).
      ROMS, saves, settings, themes and Bluetooth pairings are kept.
- [ ] Installing needs a press on the device. The companion app cannot install without it.
- [ ] Wi-Fi drops during the download: an error, no partial install, and a retry works.
- [ ] Not enough free space: a clear message, nothing written.
- [ ] An update that's ready to install is still offered after a reboot.
- [ ] `make push` from a PC (`ember-update listen`) installs a dev build.
- [ ] **Power loss during install** (pull the battery or hold power): the device still boots,
      or the card can be reflashed with ROMS untouched. Write down what happened.

## 3. Sleep, power and battery

- [ ] Short power press: sleep and wake 20 times in a row in the launcher; the screen
      and sound come back each time.
- [ ] Sleep and wake during a game (RetroArch and a port): the game carries on, sound included.
- [ ] Sleep with Wi-Fi and a Bluetooth pad connected: both come back after waking.
- [ ] Overnight sleep: battery drop measured. Write it down (the baseline for deeper sleep).
- [ ] Auto power-off after a long sleep saves the game first; quick resume restores it.
- [ ] Battery percentage tracks a full discharge from 100% to shutdown without jumps.
- [ ] Charge limit (e.g. 80%) holds, also after a reboot.
- [ ] Plugging in asks "charge or run from the charger"; no answer means it charges.
- [ ] Running from the charger below 50% charges back to the limit first.
- [ ] USB-C hub with a charger port (Settings › Battery & charging › USB-C hub power: Auto):
      - charger into the hub first, then the hub into the console: it charges, and a USB
        controller in the hub works (`dmesg | grep usb0` says "charging from the hub");
      - hub without a charger: the controller lights up within about 2 s;
      - charger into the hub after the hub is in: A on the USB-C hub power row finds it and
        charging starts; pulling the charger out again keeps the controller powered;
      - "Hub has a charger": the console never powers the hub.
      `cat /sys/module/phy_sun4i_usb/parameters/host_power`: 1 console powers the hub,
      2 charging from the hub, 3 nothing powers it.
- [ ] Performance modes (saver, balanced, maximum, per game) change the clock speed and
      a heavy game (N64, PSP, Dreamcast) stays playable on balanced.
- [ ] Brightness never ends at 0 (M + DOWN to the bottom, reboot).
- [ ] Watchdog: a frozen launcher (`kill -STOP` the launcher) resets the device, and the
      problem report shows it.

## 4. Other handhelds

For each experimental image, flashed fresh. Ask owners to run this list and attach a
photo of Settings › System › About.

| Device | Boots | Screen right way up | Buttons and d-pad | Sound | Wi-Fi | Sleep | HDMI |
|---|---|---|---|---|---|---|---|
| RG34XX | | | | | | | |
| RG34XX-SP | | | | | | | |
| RG34XX-SP (v2 panel) | | | | | | | |
| RG35XX Plus | | | | | | | |
| RG35XX H | | | | | | | |
| RG35XX SP | | | | | | | |
| RG35XX 2024 | | | | | | | |
| RG40XX H | | | | | | | |
| RG40XX H (v2 panel) | | | | | | | |
| RG40XX V | | | | | | | |
| RG40XX V (v2 panel) | | | | | | | |
| RG CubeXX | | | | | | | |
| RG28XX | | | | | | | |

- [ ] `ember-device` prints the right id on each.
- [ ] The analog sticks (RG35XX H, RG40XX H and V, CubeXX) work in N64/PSP games and in
      the menus, the right way round (up is up).
- [ ] RG CubeXX: the launcher fills the width with bars above and below; games keep their
      shape; the boot logo shows.
- [ ] RG28XX: the launcher, a RetroArch game (menu too), a built-in game (Ports) and the
      boot logo are all the right way up. If all are upside down, `echo 90 >
      ROMS/.ember/lcd_rotate` and restart, and report it. PortMaster ports and Moonlight
      aren't turned yet.
- [ ] Lid closing (SP models) puts the device to sleep and opening wakes it.

## 5. Controllers

- [ ] Xbox pad (Bluetooth): A/B by label, triggers as L2/R2, Menu = START, View = SELECT,
      Xbox button = M.
- [ ] PlayStation pad (Bluetooth and USB): Cross confirms, on-screen hints show its button names.
- [ ] Switch Pro and Joy-Cons (single and paired).
- [ ] A generic or 8BitDo pad in each of its modes. 8BitDo in D-input (its own) mode over
      Bluetooth: A (right) confirms, B (bottom) goes back, X/Y where they are printed; the
      Controllers screen says "8BitDo". In X-input mode it acts as an Xbox pad.
- [ ] Player lights: on the Controllers screen each pad shows its player. DualSense and
      DualShock 4 light bars take the card's colour (red, blue, yellow, green); DualSense
      player dots and Switch Pro lights show the number; an Xbox 360 pad's ring its quarter.
      Pressing B on the screen (leaving) turns them off.
- [ ] Bluetooth headphones/speaker: Settings › Network › Bluetooth, Y, put them in pairing
      mode, A on them. "Sound plays on: <name>" appears, the launcher's sounds and the next
      game play there, the volume buttons still work. Turning them off: "Sound is back on
      the speaker" (or the TV). After sleep and after a restart they connect again by
      themselves when they are on. Note how late the sound is in a game (expect 0.15-0.25 s)
      and whether it crackles (/roms/.ember/logs/retroarch.log).
- [ ] Headphones connected mid-game: the game's sound moves to them within a second or two
      (no crackle); turning them off mid-game brings it back to the speaker without leaving
      the game. Same for plugging in/unplugging HDMI mid-game (sound follows the TV).
- [ ] After a game on headphones, a game on the speaker has the quick sound again
      (audio_latency 64 in /roms/.ember/retroarch/retroarch.cfg).
- [ ] An Xbox Series pad over Bluetooth LE feels as quick as the built-in controls (the
      connection interval is now 7.5-11.25 ms, /etc/bluetooth/main.conf).
- [ ] Two external pads plus the built-in controls in a 4-player game (multitap switched on automatically).
- [ ] Pairing from Settings › Controls › Controllers & players; Forget works.
- [ ] A pad disconnecting mid-game and reconnecting goes back to the same player.
- [ ] In-game shortcuts (START + M quit, SELECT + R1/L1 states, hold R2/L2) work on each pad.
- [ ] D-pad filter: Light, Strong and 4-way only, globally and per game.
- [ ] Use as a PC controller, cable: Settings › Controls › Use as a PC controller › Connect with
      a USB-C cable, plugged straight into a computer. Linux and Windows see an Xbox 360
      controller, every button works, the handheld charges, M alone is the Xbox button. M + B
      held a second stops it, whichever is pressed first; so do M + B pressed three times in a
      row and M + START held 3 s, and the USB port takes controllers and the USB drive again.
- [ ] The same over Bluetooth: the computer lists "Ember RG34XX" and pairs without a code. Steam
      shows an Xbox controller. Stop, start again: it comes back without pairing (note whether by
      itself or only with Connect). The handheld's own Bluetooth controllers and headphones
      connect again after stopping.
- [ ] While connected: the screen dims after 20 s and the handheld doesn't go to sleep by itself;
      the power button's sleep and wake, and pulling the cable out and in, don't get it stuck.
- [ ] D-pad acts as Left stick, and Buttons By place, do what they say in a PC game.

## 6. TV out and HDMI-CEC

- [ ] Plugging in HDMI moves picture and sound to the TV; unplugging moves them back
      (`ember-volume route`).
- [ ] The launcher is laid out wide; text is sharp at 720p.
- [ ] Games keep their shape; PSP fills the screen; N64 and Dreamcast widescreen modes are used.
- [ ] Plugging in wakes the TV and switches its input (Samsung, LG, Sony if possible).
- [ ] TV remote: arrows, OK, Back, channel up/down = L/R, Play = START, colour keys = X/Y/SELECT/M,
      Stop leaves a game.
- [ ] Hold OK for options, hold Back for the power menu, up from the top of the Calendar or
      Clock switches views.
- [ ] Sleep and wake with HDMI plugged in.
- [ ] TV mode: on the TV the home tiles, text and list rows are bigger and game lists show
      box art; Settings > TV > Couch layout Off brings back the usual layout at once. The
      handheld's own game list view is unchanged after unplugging.
- [ ] Plugging in opens "Playing on the TV": controllers (and the handheld) join with A. With no
      other controller connected Bluetooth turns on and searches; a pad in pairing mode pairs
      by itself. Same when Ember starts with the TV already plugged in (after the start-up
      animation). Settings > TV > When the TV connects: Do nothing stops it.
- [ ] Settings > TV > Picture size 97% to 85%: the launcher's picture shrinks, black round it,
      on a TV that cuts the edges off. Games shrink the same way, keeping their shape (N64 and
      Dreamcast 16:9); a game with a bezel keeps the bezel's frame.

## 7. Night light, alarms, Clock, Calendar, Photos

- [ ] Night light warms the launcher and games, and follows its schedule.
- [ ] Overnight alarm: rings while asleep, starts quiet and rises to full volume, stops
      with a press; snooze works.
- [ ] An alarm while a game is running.
- [ ] Clock, Calendar (new event, today, display modes) and Photos with a large folder.
- [ ] Mouse input in the launcher and apps.

## 8. Launcher and library

- [ ] First boot: welcome, language, Wi-Fi.
- [ ] Each of the 5 languages: no text cut off on the built-in screen or the TV.
- [ ] Home tiles, Favorites, Recent, 2 Players and 3-4 Players lists, each switched off and on.
- [ ] Home look: square cards slide with LEFT/RIGHT, the one you're on has an orange ring and its name below; UP lights Search in the top bar, DOWN the round buttons, DOWN again the Settings gear at their end; nothing is cut off at the bottom (also with a song playing and on the TV).
- [ ] Game switcher (SELECT) shows where each game was left off.
- [ ] Search from Home (R2) and inside a console.
- [ ] Discover changes daily; video previews play when resting on a game.
- [ ] Screensaver plays footage; A starts that game.
- [ ] List, Grid, Box art and cartridge views with 1000+ games: scrolling stays smooth.
- [ ] Box art download (`ember-scrape`) for a full console; missing art shows a fallback.
- [ ] Every built-in theme, all 3 styles (Flat, Glass, Gloss), RGUI themes, frame-style themes.
- [ ] A theme made in the companion app's theme maker appears and applies on the device.
- [ ] Settings > Network > Use the card on a computer: the drive has music, videos and photos folders,
      and the screen names them. Copy a song, a movie and a picture in, eject, press B: they show in
      Music, Videos and Photos.
- [ ] The same with a second card in: the computer shows two drives, the screen says both cards are
      there, and after B both are back (games from the second card in the lists).
- [ ] Update from the drive: copy a newer emberos-<device>-<version>.img.xz into the update folder,
      eject, press B. A message says it was found; Settings > Update Ember OS shows progress, then
      "ready to install". Install it: the new version starts and the file is gone from the folder.
      Also try another handheld's file and a file cut short: a clear message, nothing installed.
- [ ] Music (Home): folders, A plays from a song, X shuffles, cover and title show, L/R song, LEFT/RIGHT seek, Y repeat; keeps playing while browsing. A game with Music in games Off: music waits and goes on after. On/quieter: music keeps playing under the game sound (speaker, TV); with Bluetooth headphones it waits. In the in-game menu (M): X pause, L/R song.
- [ ] Music playing and the device left alone: the screen goes off instead of sleep; a button brings it back.
- [ ] Music library by tags: with a few hundred songs copied in, open Music. Artists and
      Albums show the folder names at once, then the tags' names within minutes (watch
      `/roms/.ember/music-tags.tsv.status`: "scanning", then "done"). Artists > an artist >
      an album lists the songs in track order; A plays that album, "All songs" all of the
      artist's. Genres and Composers show only when the tags have them. Opening Music again
      later is quick (only new songs are read). B goes back one list at a time.
- [ ] Playlists: copy an .m3u from a computer or another handheld (music/Playlists/). It shows
      under Playlists with its songs in order, songs it can't find left out. Y on songs,
      albums or artists adds them to the Quick list; in the Quick list Y takes one off,
      "Save as a playlist" writes music/Playlists/List <date>.m3u8 (check it plays on a
      computer too), "Clear the quick list" empties it. The Quick list survives a restart.
- [ ] Now playing options (START): sleep timer 15 min pauses the music after 15 minutes (and
      "After this song" stops at the end of the song); a rating of 4 or 5 dots puts the song
      in Playlists > Top rated; Shuffle "Albums" plays whole albums in a random order;
      a song played 30 s shows in Most played. New songs copied in show first in Recently
      added. Ratings and counts are in /roms/.ember/music-stats.tsv and survive a restart.
- [ ] Gapless: a live or classical album (songs that run into each other) plays from one song
      to the next with no gap or click, and Now playing moves on at the right moment. Seeking
      and L/R still work in the middle of it.
- [ ] Volume leveling (START > Volume leveling: Songs or Albums) with songs that have
      ReplayGain tags (foobar2000, MusicBrainz Picard): loud and quiet songs end up alike, and
      the quality line says "leveled". Off: exactly as before.
- [ ] USB DAC: plug a USB-C DAC or USB-C headphones in while music plays. Within a few seconds
      "Sound plays on: <its name>" shows and the song goes on there from the same place; the
      volume keys still work. A 24/96 FLAC shows "played at 96 kHz, 24-bit on USB audio" (the
      rate the DAC really opened at). Unplug: back on the speaker, same place. A game started
      with the DAC in plays its sound there too.
- [ ] Bluetooth codec: with aptX headphones connected, START on Now playing has "Bluetooth
      codec"; choosing aptX or aptX HD keeps the song going and the quality line says
      "over Bluetooth, aptX HD". Disconnect and connect again: the same codec is used.
- [ ] Album covers (Music > Album covers): the albums as a grid of covers, from cover.jpg /
      folder.jpg beside the songs or the picture inside them (these appear one by one the first
      time). Moving through 100+ albums stays smooth; A opens an album and B comes back to the
      same place in the grid; L/R jump by letter.
- [ ] Scrubbing: on Now playing hold RIGHT: the time and bar run ahead without stutter, and
      the song goes on from there when you let go (one jump, not one per step).
- [ ] Music resume: play a song, skip to the middle, turn the device off and on. Music opens on
      that song, stopped at about the same place (within 15 s); A plays on from there, in the
      same folder or All songs as before. A song that was deleted meanwhile: Music opens on the list.
- [ ] Hold: music playing in the launcher, a short power press turns the screen off (no
      sleep); the music goes on, A/B/D-pad/L/R do nothing; the power button turns the screen
      on again. Twenty times in a row. Music paused: the power button sleeps as usual. In a
      game with Music in games on: the power button sleeps. Held, let the last song of a
      folder end (Repeat off): the screen comes back on by itself and buttons work.
- [ ] Music and Videos lists: L/R go to the previous/next letter (the letter shows big);
      holding DOWN speeds up, and after 2 s goes a letter at a time.
- [ ] Music quality, Music in games Off, headphones in the jack: a 24-bit/96 kHz FLAC says
      "played at 96 kHz, 24-bit" and `cat /proc/asound/card0/pcm0p/sub0/hw_params` (over
      `make ssh`) shows rate 96000 and S32_LE; a 44.1 kHz MP3 shows 44100. Volume up/down still
      works on both, with no click or full-volume burst at the start of a song. Music in games
      On: "at 48 kHz, mixed for games", and a game still has its sound. Bluetooth: "over Bluetooth".
- [ ] Videos (Home): 480p and 720p MP4 play smoothly with sound; LEFT/RIGHT, UP/DOWN seek; A pause; B and open again picks up there; Y from the start.
- [ ] Delete a game: the warning doesn't cover the menu, and the game is gone from every list.
- [ ] Play time: play a game for a few minutes, close it; About this game and Recent show the
      time, the number of times played and the date. Time asleep in the game isn't counted.
      A game with play time from a Knulli card shows both added together.
- [ ] Most played: lists the longest-played games in order; can be switched off in Home screen.
- [ ] Today's game: the Home tile shows the same game all day (also after a restart), a new one
      the next day (change the date), never a port, Steam game, hidden game or arcade BIOS. Play it
      10 minutes (one go or several): a "done" message, the streak goes up by one; skip a day and it
      starts again from 1. With two or more players each has their own streak, all shown on the
      screen. Can be switched off in Home screen.
- [ ] Collections: X > Collections > New collection makes a Home tile; A adds/takes out a game,
      Y renames, X twice deletes (the games stay). A deleted game leaves its collections.
- [ ] Hide game: gone from its console, Favorites, Recent, Search, Discover and collections.
      Settings > Library > Hidden games shows them marked "(hidden)"; X > Unhide game.
- [ ] A game options menu with more items than fit scrolls, with a scrollbar.
- [ ] Bezels (BEZELS.md): Settings > Display > Download bezels (Wi-Fi) fills ROMS/.ember/bezels.
      Bezels > Artwork: a SNES and a Game Boy game show their picture round the game, the game
      exactly in the hole, nothing over it in RetroArch's menu. Theme frame: a frame in the theme's
      colours. X on a game > Bezel: Off for one game; A there for the whole console. A GBA game on
      the RG34XX shows no bezel (fills the screen). On a TV over HDMI: a 16:9 picture. On the
      CubeXX: theme frame above and below. Linux/Windows/Mac app, full screen: same at the
      monitor's size; in a window: no bezel.

## 9. Second SD card

- [ ] A Knulli card, a Batocera card and a muOS card in slot 2: games, box art, videos,
      descriptions, player counts and play time all show up.
- [ ] Multi-disc `.m3u` games and disc switching.
- [ ] exFAT, FAT32, ext4 and NTFS cards all mount.
- [ ] Removing the card while in the launcher, and inserting it later.
- [ ] Afterwards, the card still works in the other OS.

## 10. Games and emulators

One known-good game per system: it starts, has sound, saves, loads a state and quits back
to the launcher.

- [ ] Game Boy / Color / Advance, NES, SNES, N64, DS (stylus with L2), Virtual Boy
- [ ] Mega Drive, Master System, Game Gear, SG-1000, Sega CD, 32X, Dreamcast, NAOMI/Atomiswave
- [ ] PlayStation (multi-disc), PSP
- [ ] FBNeo, MAME 2003-Plus, Neo Geo
- [ ] Neo Geo Pocket/Color, PC Engine/CD, WonderSwan/Color
- [ ] Atari 2600/7800/Lynx, MSX
- [ ] Screen filters and picture sizes, also per game.
- [ ] Emulator choice (X on a game > Emulator): a game started with mGBA/PicoDrive/MAME 2003-Plus
      instead of the usual core, and A making it the default for the whole console.
- [ ] Fast-forward, rewind, screenshots, cheats, RetroAchievements login.
- [ ] Missing BIOS: a clear message, not a black screen.
- [ ] In-game menu (M tapped in a game, default "Quick menu"): RetroArch's Quick Menu at once, in
      the theme's colours with the game paused behind it; B or M goes back to the game. Save States >
      Save/Load State shows the slot's picture. Close Content goes back to Ember (not RetroArch's
      main menu). Works with PlayStation and PSP too, with no wait.
- [ ] Settings > Controls > M in a game = Ember menu: the game closes and Ember's menu shows over a
      picture of that moment. How long Resume takes on GBA, SNES, PlayStation and PSP (the menu
      reopens the game). Save state to slot 3, play on, M > Load state > slot 3: back where it was
      saved, with the right picture. A slot saved with SELECT + R1 shows in Load state.
- [ ] Ember menu > RetroArch menu: the game comes back with RetroArch's menu open; M closes it.
      With RetroAchievements hardcore on, the Ember menu setting gives the quick menu instead.
      M in a game = RetroArch menu: RetroArch's whole menu, as before. M + START still quits,
      M + volume still sets brightness.
- [ ] Settings > System > On start-up = Resume last game: after the start-up animation the last
      game continues; B during the animation goes to Home. Pull the battery (or reset) within 20 s
      of that start: the next start goes to Home with a message, then resumes again after that.
- [ ] Settings > Library > BIOS & game check: consoles with games listed first; a missing
      syscard3.pce / lynxboot.img shows "BIOS missing"; a wrong copy shows "Wrong BIOS file".
- [ ] Starting a PC Engine CD game with no syscard3.pce: a message first; starting it again
      within 20 s tries anyway.
- [ ] "Check games" on Wi-Fi: lists download once (DATA/ember/romcheck/dats), then a toast
      with verified / problems / unknown; a game's "About this game" says "Verified good dump".
      Time it on a full card (N64 and GBA games are the slow ones).

## 11. Ports

- [ ] Apotris, Tic Tac Toe, Felt Solitaire, Snake, Aetherwake, Honey Ace, Emberling, Bastion and Brightguard: start, play, and
      quit cleanly (START + M and their own quit).
- [ ] Snake (Ports): the d-pad steers and quick double turns (up then left) both happen; the
      snake can't reverse into itself; eating grows it, adds to the score and it speeds up;
      a star treat shows after every 5th treat and blinks out after a few seconds; with
      Walls on, a wall or your own body ends the game, with Walls off it comes back on the
      other side; START pauses and resumes; the best score per Walls setting is still there
      after quitting and starting again (kept in /roms/.ember/.config/ember-games/snake.sav).
- [ ] Bastion: runs smoothly with ten or more towers and a wave on the road (also at double speed,
      R2). L/R choose a tower, A builds and upgrades, Y changes who it aims at, X twice sells,
      SELECT sends the next wave, START pauses. Quit in the middle of a run: Continue brings back
      the wave, the gold and every tower (kept in /roms/.ember/.config/ember-games/bastion.sav).
- [ ] Brightguard: smooth in the town, the field and the Tollhouse, and the wait on entering each is short.
- [ ] Brightguard together: hold a world on one device, join it from another on the same Wi-Fi, fight side by side,
      then quit the holder. The other takes over within a few seconds and both keep their characters.
- [ ] Emberling: the backgrounds scroll smoothly with no stutter in all four worlds (play 1-1, 2-1,
      3-1 and 4-1). B or A jumps, holding it jumps higher, Y or X runs, DOWN + jump drops through a
      thin ledge, the snowy levels feel slippery. Stomping a puddle, drip or cloud bounces you; the
      icicle crawler and spikes hurt. A lantern saves your place and refills hearts. START pauses.
      Clearing a level unlocks the next one, and its time, sparks and shards still show on the level
      screen after a restart of the console.
- [ ] Emberling story and powers: New story plays the opening scenes (A next, START skips). Clearing
      1-3, 2-3 and 3-3 plays Old Wick's scene and gives a new power: a second jump, a dash on L or R,
      and a glide while holding jump. Each of the first nine levels has one shard you can only reach
      with the next power. Sparks you collect go to The Hearth, where upgrades (more hearts, magnet,
      shield, speed) stay bought after a restart. Memories shows a story note for every shard found.
      In 4-3 the grey fog chases you, and finishing it plays the ending (all 36 shards: the full one).
- [ ] PortMaster install from Settings › PortMaster, then install and run a light port and a heavy one
      (Super Mario 64, Sonic, Doom, Cave Story).
- [ ] A port that runs out of memory comes back to the launcher.
- [ ] Port updates (Settings › Library): with a port installed a while ago, A checks and
      shows "N to update"; A again updates and its saves are still there; a day later the
      launcher checks by itself and says so on Home.
- [ ] After installing PortMaster, `ember-portmaster info` (over `make ssh`) ends with
      "OK: PortMaster sees Ember on an RG34XX". Each PROBLEM line is a bug: write it down
      (the stick count above all: the RG34XX has none, so it must say 0). The same text is
      in the problem report under "portmaster".
- [ ] `ember-ports verify` (with Wi-Fi) prints "ok" for every port. Installing a port that
      needs sticks (any `analog_2` one, by adding it to DATA/ember/ports.cfg) says "it needs
      analog sticks" and downloads nothing.
- [ ] Decomp and recomp test set, each with your own game files, from install to playing a
      minute and quitting with START + M. Write down the frame rate feel and any problem:
      Sonic Mania (light 2D, SDL2), Zelda: A Link to the Past (zelda3), SpaghettiKart
      (OpenGL ES), Ship of Harkinian (heavy, first-start ROM conversion) and Rez (power).
- [ ] A port installed through PortMaster (Sonic Mania): X > About this game starts with
      "Your game files:" and the port's own note (where Data.rsdk goes). Ports with no
      note in their port.json show no such line.
- [ ] `ember-portmaster info` has a "-- graphics" part: GLES=3.1 or newer, GL_RENDERER
      naming Mali-G31 (Panfrost), and an SDL2 version. A "no OpenGL ES 3.1" PROBLEM there
      means the GameCube and Wii ports (Galaxy, Sunshine, Luigi's Mansion) can't run.
- [ ] With less than 1 GB free on the card, the first start of a port says how much is free
      and doesn't start; pressing A again starts it anyway. Later starts don't ask again.
- [ ] Copy a PortMaster-style port zip into `ports/autoinstall` (USB or the companion app):
      within a few seconds "Installed ... under Ports", the zip is gone and the port starts.
      A zip that isn't a port stays, with the reason shown once (not every few seconds).
      Do it on the second card too: the port goes to that card's ports folder.
- [ ] Runtimes mount (the kernel has squashfs and loop; util-linux mount): install and start
      Burst (a Godot "frt" runtime) and Duck Dodge (the Weston runtime) from PortMaster.
      The first start downloads the runtime into PortMaster/libs and the game opens.

## 12. Network features

- [ ] Wi-Fi: scan, join with a password, forget, reconnect after sleep and reboot.
- [ ] Play together on your own Wi-Fi with two devices: the tile appears on the second
      device and joins; leaving works on both.
- [ ] Netplay through RetroArch's relay and the lobby list.
- [ ] Moonlight: pair with a PIN, stream, START + M ends the stream.
- [ ] Syncthing: pair, a save made on the device appears on the PC and the other way.
- [ ] Cloud saves: sign in on the PC app with the card in (Settings > Saves), the handheld
      then shows the login; turn it on; play on the handheld, the save appears in the cloud
      drive's Ember/saves and on the PC after it starts; the same save changed on both keeps
      a .conflict1 copy; Back up saves, then Restore last backup puts it back and keeps the
      replaced save in .ember/cloud/undo; with Wi-Fi off it says why and nothing is lost.
- [ ] Cloud saves on Android (APK built with -PrcloneVersion): rclone.conf in Download.
- [ ] Companion web app: upload a game, a BIOS, a theme, music and a video; download saves;
      change a setting (the launcher picks it up); battery chart; diagnostics.
- [ ] Companion app > Videos & music, from a phone: a movie over 1 GB goes in on battery with the
      device left alone for longer than its sleep time (10 minutes). It stays awake until the file is
      in, sleeps by itself afterwards, and the movie plays in Videos.
- [ ] Videos, chapters: a video with "<name>.chapters.txt" beside it (tools/video-chapters.py makes
      one) or with chapters inside. START lists them, A goes there, SELECT goes to the next, also
      while paused; the marks on the bar fit. A video without any keeps its old buttons.
- [ ] Companion app > Videos & music with a second SD card in: pick it under Card, send a video and
      an album. They land in videos/ and music/ on that card and play in Videos and Music. Without a
      second card there is no Card choice.
- [ ] Network share (Settings › Network): turn it on; from Windows `\\<address>\Games`,
      from a Mac Finder › Go › Connect to Server `smb://<address>/Games`, user ember and
      the password shown: copy a game in and a save out. FileZilla/WinSCP on
      `sftp://<address>`: same. `ssh ember@<address>` is refused a shell. Y makes a new
      password (the old one stops working); turn it off and both stop; it comes back on
      after a reboot if it was left on. Developer builds: key login as root still works.
- [ ] Send to another Ember (two devices on the same Wi-Fi): X on a game > Send to another
      Ember lists the other device by name and model within a couple of seconds. Send:
      the other device asks; B there says no thanks on both. A: progress on both, then the
      game is in its console's list with its box art, and its saves work there (a
      .cue/.m3u game keeps its folder and all its discs). A save the receiver already had
      that differs is in .ember/ember/received-backups/<time>/; one that was the same is
      left out. Saves only (LEFT/RIGHT) sends no game. Settings > Saves > Send all saves.
      A PS2/GameCube game to an H700 is turned down with why. Receive from other Embers
      off (Settings > Network): the device doesn't show up. B mid-send on either side:
      no .part file left behind. Note MB/s on Wi-Fi.
- [ ] Problem report (`ember-diag share`): no network names, addresses, controller names,
      accounts or game names in it.

## 13. Linux app (`make launcher`, `make package-desktop`)

Write down the distribution, desktop (GNOME, KDE, Steam Deck game mode...), X11
or Wayland, and graphics card.

Start-up and packaging
- [ ] Starts in a window and full screen at 1080p and 4K.
- [ ] Built on Ubuntu or Fedora (their compilers check buffer sizes): starts without
      "buffer overflow detected".
- [ ] `make package-desktop` makes both the tarball and `Ember-<version>-x86_64.AppImage`
      in output/release.
- [ ] The AppImage, marked as a program, starts by double-click on at least two other
      distributions (e.g. Ubuntu LTS and Fedora), and on one without libfuse2 installed.
- [ ] The AppImage starts its own RetroArch and a core (a NES and a PS1 game).
- [ ] Steam started from the AppImage (and a Steam game) works: Ember's libraries
      don't leak into it.

Controllers (each: Xbox, PlayStation 4/5, Switch Pro, 8BitDo, Steam Deck built-in)
- [ ] Moves through the menus over USB and Bluetooth, plugged in before and after Ember starts.
- [ ] The same pad works in a RetroArch game, with the same in-game shortcuts as on the handheld.
- [ ] In Dolphin/PCSX2 (first start): the controller setup Ember writes works.
- [ ] START + SELECT held closes a separate emulator and a Heroic game; during a Steam
      game it only makes Ember stop waiting (the game keeps running).
- [ ] Two pads: player 1 and 2 in a 2-player game.
- [ ] Rumble in a game that has it.

Steam
- [ ] Installed games appear under Steam with their covers.
- [ ] A game starts, and Ember comes back when it ends, not before (Steam already open,
      and Steam closed when the game was picked).
- [ ] Steam Big Picture (in the Steam list, desktop only) opens Big Picture.

SteamOS and Bazzite (Steam Deck, ROG Ally, Legion Go, Bazzite PC)
- [ ] `tools/steamdeck-install.sh` in Desktop Mode asks to close Steam, adds Ember to
      Steam with its cover, banner, hero, logo and icon, and Steam starts again.
- [ ] `ember-steam-shortcut` run twice leaves one Ember in Steam; `--remove` takes it out.
- [ ] In Game Mode: Ember opens full screen from the library; the Deck's controls work
      (Steam's default layout for non-Steam games); Power > Switch to Desktop works;
      quitting goes back to Steam.
- [ ] A Steam game started from Ember in Game Mode: the overlay (Steam button) works,
      Ember comes back when the game ends.
- [ ] Settings > Library > Emulators: A on Dolphin (not installed) installs its Flatpak
      without a password; the row says Installing..., then Ready (Flatpak); a GameCube
      game then starts in it. Same in Game Mode.
- [ ] A PS2 game with the PCSX2 Flatpak finds the BIOS (Ember's bios folder, or EmuDeck's).
- [ ] RetroArch as a Flatpak (org.libretro.RetroArch) plays a NES game, with its cores.
- [ ] EmuDeck: games in ~/Emulation/roms and on the SD card (Emulation on the card) show
      with no setup; Settings > System lists the EmuDeck folder.
- [ ] RetroDECK: games in ~/retrodeck/roms (and a moved roms folder) show with no setup.

Flatpak (`flatpak/README.md`; the Flatpak workflow's ember.flatpak)
- [ ] Installs and starts on SteamOS and Bazzite, and on a desktop distribution.
- [ ] Finds and starts the computer's RetroArch, a Flatpak emulator, and a Steam game.
- [ ] `flatpak run --command=ember-steam-shortcut io.github.wilsonsamiano.emberos`
      adds the Flatpak to Steam; it starts from Game Mode.

Heroic (GOG, Epic, Amazon) and GOG installers
- [ ] Installed Heroic games appear under Heroic, for each store used; not-installed
      ones and DLC don't. Covers arrive within a minute (with a network).
- [ ] The Flatpak Heroic and the AppImage/.deb/.rpm one both work.
- [ ] A game starts without Heroic's window, from Heroic closed and from Heroic open
      (write down whether Ember waits for the game or comes back at once).
- [ ] A Windows game (Wine/Proton set up in Heroic) and a native Linux GOG game.
- [ ] A game installed with GOG's own Linux installer (~/GOG Games) appears under GOG and starts.

## Start-up time (handheld)

The launcher starts once the scripts up to S23 are done; network, Bluetooth
and sharing (S24 on) start beside it (`/usr/libexec/ember-rc`). After a start,
`/tmp/ember.log` (kept in `ROMS/.ember/logs/diag`) has a `boot:` line with the
second each script started, `sound-ready`, and `started at`, `first frame at`
and `menu at` from the launcher. Check after a change to the start-up:

- the games are counted on a thread while the animation plays: the `ready, in s:`
  line says when the settings, theme, screen and games were done
- the start-up chime plays, and the volume is the one saved
- Wi-Fi, a Bluetooth pad and save sync come back by themselves
- power off right after the logo: the next start has no "not properly
  unmounted" from the cards
- use the card on a computer, then stop: the games are back
