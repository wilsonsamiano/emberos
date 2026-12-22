# Ports library (decomp and recomp ports)

PC ports of console games rebuilt from their code, such as Ship of Harkinian
(Ocarina of Time) or Ghostship (Super Mario 64), show under **Ports** on the
handhelds and under **PC Ports** in the computer app, even before they are
installed.

## Handhelds

- **Starting one that isn't installed** downloads it in the background from
  PortMaster's own lists (PortMaster-New, and PortMaster-MV where the Nintendo
  decompilations are), checks it against PortMaster's checksum and unpacks it
  into `ports/`. PortMaster itself comes first if it isn't there yet. Needs
  Wi-Fi.
- **The game's files come from your own ROM.** Ember never downloads them. It
  looks in the `n64` folder of both cards for the right cartridge (by the game
  code in the ROM header, any byte order, also inside .zip), converts it to
  .z64 and copies it to where the port wants it (`ports/soh/baseroms/`, ...).
  The port builds its files (`oot.o2r`, ...) from it on the first start.
- If the ROM isn't there, Ember says which one is needed; starting the port
  again after copying it in is enough.
- **Only ports that fit the RG34XX.** Before downloading, Ember checks what the
  package needs the way PortMaster does (its `reqs`, `arch` and `min_glibc`):
  a port that needs analog sticks, more memory, a stronger handheld or 32-bit
  support says so instead (for example "it needs analog sticks"). The device's
  capabilities are PortMaster's own (`ember-portmaster info`), else an RG34XX's.
  `ember-ports verify` checks Ember's own list against PortMaster-Info's list
  for the RG34XX (`rg34xx-h:ALL`); run it when adding a port.
- **Ports from a zip** (ones not in PortMaster's lists, such as Super Mario
  Galaxy, Sunshine, Luigi's Mansion or OpenCrossing, which come as
  PortMaster-style zips): put the zip in `ports/autoinstall` on either card.
  Within a few seconds Ember checks it (start scripts at the top of the zip,
  fits this handheld by its `port.json`, room on the card), unpacks it into
  that card's `ports/` and removes the zip, as PortMaster's own autoinstall
  folder does. One that can't be installed stays, and the message says why;
  it is tried again when that folder changes.
- **What your game files are and where they go**: a PortMaster port's own note
  (`attr.inst` in its `port.json`) is at the top of its About this game page.
- **Room for the first start**: ports that turn your game into their own files
  the first time (Ship of Harkinian, the GameCube and Wii ports, Galaxy about
  3.5 GB) fail half-way on a full card. Before a port's first start Ember wants
  1 GB free, or the size of the largest disc image in its folder, and says how
  much is free if not; starting it again within a minute starts it anyway.
- **OpenGL ES 3.1 and SDL2** (the GameCube and Wii ports need both): Mesa's
  Panfrost driver for the Mali-G31 and the system's SDL2 (KMS/DRM, OpenGL ES).
  `ember-portmaster info` reports both under "-- graphics" (`ember-glinfo`).
- **Plain `.sh` ports** in `ports/` (The Simpsons Arcade Game, Pocket Native
  builds, your own) start like any other: `ember-port` runs them in their own
  folder, with PortMaster if there is one and without it if not.

## Pokemon: Gen1Recomp and Pokemon Fulldex

Two Pokemon ports that PortMaster doesn't list yet. Ember gets each one from
its own project's GitHub releases (its PortMaster-style zip for handhelds,
checked against GitHub's sha256) and unpacks it into `ports/` like any other.

- **Gen1Recomp** rebuilds Pokemon Red, Blue and Yellow from your own US
  cartridge. Ember looks in the `gb` and `gbc` folders for the unchanged US
  ROMs (by SHA-1, any file name, also inside .zip) and copies each into
  `ports/gen1recomp-sbc/lovegame/`. Pick the game's tab and **Choose ROM**
  the first time. On handhelds Ember changes it a little (port-patches/): the
  D-pad moves between buttons and A presses them (the mod list too; it starts
  in the game's own button mode, and Y still switches to the pointer), and
  pages are drawn smaller so they fit 720x480. Ember updates it (Settings › Library ›
  Port updates) and its own updater stays off. On a computer it is
  the project's AppImage (Linux), and you pick the ROM in its menu.
- **Pokemon Fulldex** plays the DS and GBA games (Ruby to White 2) in
  widescreen. Ember looks in the `nds` and `gba` folders (by the game code in
  the cartridge header, any language, also inside .zip) and copies every one
  it takes into `ports/pokemonfulldex/roms/`, unzipped. A game added later is
  copied the next time it starts (a DS game takes a moment and uses its size
  again on the card). Handhelds only. A new install starts with the widescreen
  world drawn by the processor (WORLD ON GPU off in the pause menu): on the
  graphics chip it needs OpenGL ES 3.2, which Ember's Mali driver doesn't have,
  and came out black. An install from before that is switched over once, the
  first time it starts after the update.

## Computers (Linux now; the list already has room for Windows and macOS)

- **Starting one that isn't installed** asks GitHub for the project's newest
  release (test releases only where ports.cfg says so), picks the download for
  this computer by its file name, checks GitHub's sha256 when it gives one and
  unpacks it into the data folder (`~/.local/share/ember/ports/<id>`), also an
  archive inside the archive. A newer release unpacks over the old one, so
  saves and settings stay.
- The ROM goes beside the program (or where `pc-rom-to` says). The N64
  recompilations (Zelda 64 Recompiled, Banjo Recompiled) ask for it in their
  own menu the first time; Ember puts a copy in their folder and says where.
  They get a `portable.txt`, so their settings and saves stay in that folder.
- Starting an installed one runs `ember-ports run`, which starts the program
  in its folder (AppImages without FUSE, as on some Steam Decks, unpack and
  run).

Ports on computers: the 8 above, Zelda 64 Recompiled, Banjo Recompiled and Gen1Recomp.
The download names for each project are a best guess from their release
pages and installers (Lutris); a port whose download isn't found says so.

## Steam games for your handheld

Settings › Library › Steam games for your handheld, in the computer app (not on
Windows yet), or X on a Steam game. Steam itself doesn't run on the handheld:
some games have a PortMaster port that runs there with the files of your own
copy. Ember finds them in this computer's Steam library, copies only the files
the port needs and sends them with the port's package to an Ember handheld on
the same Wi-Fi (Send to another Ember), or to a handheld's card in this
computer. The package goes last, into `ports/autoinstall`, so the handheld
checks and installs it by itself. It needs PortMaster on the handheld.

- **Only games the handheld can run.** `launcher/steam-ports.cfg` holds the
  ports PortMaster lists for the RG34XX (`rg34xx-h:ALL`) that also pass Ember's
  own checks: no analog-stick-only, 32-bit or 2 GB ports. Before sending, the
  package is looked up again in PortMaster's list for the model that answers,
  and a handheld that isn't listed is refused.
- **The right version.** Some ports want the Windows files (Steam: Properties,
  Compatibility, a Proton version) or an older version. Ember says which; for
  one that only Steam's console has, it copies the line to paste there.
- `ember-steamports verify` checks the list against PortMaster's current one;
  run it before a release. `tools/test-ember-steamports.sh` tests the rest
  without a network.

## Updates

Settings › Library › Port updates. `ember-ports check` looks for newer builds
of the ports that are installed and writes them to `ports-updates.txt` in the
data folder; the launcher also checks by itself once a day when it is online
(not in the first half minute) and says when there is something new. A on the
row checks now, or, when there are updates, installs them all
(`ember-ports update all`): the new build unpacks over the old one, so saves
and settings stay.

- **Handhelds**: every port in `ports/` that has PortMaster's `port.json`,
  whoever installed it (Ember, PortMaster or the player), is looked up in both
  of PortMaster's lists. What is installed is known from Ember's record
  (`ports-installed.json`: the package's md5, written at each install), else
  PortMaster's own (`port.json` "status"), else the date the port's files were
  written against the date PortMaster last updated the package.
- **Computers**: the GitHub release that was installed (`ember-port.json`)
  against the newest one with a download for this computer.

## Box art

Every port in the catalog ships with bundled portrait box art in
`launcher/boxes/<id>.png` (600×840), used by default ahead of PortMaster's
covers and screenshots (with any PortMaster screenshot kept as the in-game
thumbnail). Built-in Ports games likewise prefer their bundled covers in
`/usr/share/ember/ports/images/` even if an older card copy exists. For any
port without a bundled box, `ember-ports art` fetches real covers from
PortMaster's repositories and falls back to `libretro-thumbnails`
(`boxart-repo` / `boxart-name` in `ports.cfg`).

## The list

The list is `launcher/ports.cfg` (format at its top). `ember-ports list` shows
the state on a device. After changing the list, `EMBER_PORTS_CFG=launcher/ports.cfg
launcher/ember-ports stubs launcher/ports-get` writes the handheld placeholders
and `... stubs launcher/ports-get-pc --pc` the computer ones.

Ports in the list (Dec 2026): Ship of Harkinian, 2 Ship 2 Harkinian
(PortMaster calls it Ship of Harkinian 2), Starship, Ghostship, Super Mario 64
Co-op DX, SpaghettiKart, Lighthouse (Banjo-Kazooie), Perfect Dark. All are
listed by PortMaster for H700 devices; how well each runs with 1 GB of memory
is untested. Since Dec 19 2026 also Gen1Recomp and Pokemon Fulldex (above),
from their own releases; neither has been tried on an RG34XX yet.

On handhelds without sticks (RG34XX, RG35XX Plus/SP/2024, RG28XX) these N64
ports move with the analog stick only, so the first time each one starts
`ember-port` sets the D-pad to move you in the game's own control settings
(`ember-port-dpad`; Super Mario 64 Co-op DX in `ember-port` itself). Star Fox,
Ocarina of Time, Majora's Mask and Mario Kart: the D-pad also moves the
stick. Ghostship: that, plus the camera on L1/R1 and X/Y as in Co-op DX.
Lighthouse: the game's own Pocket layout. Perfect Dark: the D-pad moves and
turns instead of being the C buttons. `.ember-dpad` in the port's folder marks
it done (delete it to do it again), and the settings before are kept as
`<file>.ember-before`. Not tried on a device yet.

Not yet: Windows and macOS (the list has room; `ember-ports` needs Python),
Android, updates without starting the port, and ports that need files a ROM
can't give (Sonic's Data.rsdk). The N64 recompilations have no ARM handheld
builds.
