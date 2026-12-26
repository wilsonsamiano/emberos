# Brightguard

A small 2D online role-playing world for up to six, with no server. Six jobs
that each level on their own and add their skills together, men and women to
play, parties, links and bursts, animals to ride, six places to explore and a
beacon that every fight in the world helps to light.
It runs on Ember handhelds, Linux, Windows, macOS and Android, and everything
in it, the pictures and the music included, is made by the code in this folder.

## How it works without a server

One of the players' own devices holds the world.

- **Alone:** the same world runs inside the game. No network is used.
- **Together:** one player picks *Play, and let others join*. The others, on the
  same network, see that world in their list. Computers, tablets and handhelds
  can all hold it, and all mix. `ember-brightguard --serve` (or `brightguard
  --serve`) holds it without a window, for a computer that is always on.
- **Characters** belong to the player, not to the world. They are saved on the
  player's own device, so the same character plays alone, in a friend's world
  and in their own. *Move to another device* copies one with a four-digit code.
- **When the holder leaves,** the player who has been there longest takes over
  and the others join them, within a few seconds. If nobody is left to join,
  the game goes on alone.
- **Different versions** can't mix: the game compares its maps and rules when it
  joins, and says which device needs the update.

The holder's device decides what happens, so play with people you trust.
Playing over the internet needs the two devices on one private network (a VPN),
and then the address typed in by hand.

## Network

Worlds are found on UDP 55440 and played on TCP 55441 (up to 55444 when that is
taken). A firewall on the *holder's* computer has to let them in. With ufw:

    sudo ufw allow 55440:55444/udp && sudo ufw allow 55441:55444/tcp

Joining needs nothing.

## Controls

| | Handheld or controller | Keyboard | Touch |
|---|---|---|---|
| Walk | D-pad or stick | Arrows | Drag at the lower left |
| Choose a target | L / R | Q / W | Aim, or tap it |
| Talk, fight, use an action | A | Enter | The big button: it says what it does here |
| Last action again | X | C | Again |
| Rest, get down | Y | V | Rest, or Down |
| Call your vesperwing | Hold Y | Hold V | Ride |
| Fly, land | X in the saddle | C | Fly, Land |
| Stop, back | B | Esc | Stop, or Back |
| Menu | START | P | Menu |
| Chat | SELECT | Tab | Chat |
| Eight quick skills | Hold L2 or R2, then A, B, X or Y | 3 to 0 | The names above the buttons |
| Map, bag | R2, L2, a short press | 2, 1 | from the menu |

F11 switches full screen. Chat has ready-made phrases and an on-screen keyboard;
a real keyboard types straight in.

### Upright and flat

Phones and tablets can be held either way, and the picture turns with them, also
in the middle of a fight or a talk (`fit_screen()` in `main.c`). Upright the
buttons sit under both thumbs, menus rise from the bottom, and a list scrolls
when you push it. Menu > Screen on Android keeps the picture one way. A tall
window on a computer gives the upright picture too. The short side is always 480
of the game's own pixels: `EG_SIZE=480x1066` is a phone, `480x768` a tablet.

## Jobs and skills

Old Tam changes your job. Each job has its own level and weapon, and what any of
them has learned works in all of them. (A job you have never fought in teaches
nothing yet.) The other jobs also add a little HP, MP, attack, defence and magic.
The Actions menu has a page for each job; hold L2 or R2 there and press A, B, X
or Y to put a skill on that quick button.

## The story

Chapter One, "The Letter", has thirteen scenes and runs from level 1 to the Toll
Warden. Chapter Two, "The Second Light", has twelve more and goes on from there to
level 15, in a town in the snow that nobody remembers. Each character is at its own place in it, also in a friend's world. A
gold mark shows where it goes on, on the map too; Menu > Story has the next
step and the scenes seen so far. While a scene plays no monster comes after
you. One answer near the end is kept for later chapters. Everyone's own tasks
from Captain Ysolde go on beside it.

The story is for the whole family, PG-13 at most: people get lost and are
found, wrongs are owned up to and forgiven, and light wins. Nobody dies in it.
No gods, spirits, curses or dealings with dark powers, no undead, no blood,
and nothing cruel made to look good. New scenes, foes and items keep to that.

## Houses
Every house can be walked into through its door, and is as large inside as
outside. Bram, Pell, Orla, Old Tam and Joss keep shop indoors, Nell, Sela and
Bran sell a few things, and 25 people have something to say that changes with
the story. Most have an errand: bring something, chase something off, or carry
something to someone in another land. Errands stand under Menu > Tasks.

Every house has an upstairs, the inn two. The Beacon, the windmill, the
lighthouse and the Fell Beacon are open too: stairs lead up to a loft, and a
ladder from there to the gallery at the lamp, where the real land lies below in
both views. X, or the hatch, leads down again. Nobody is saved up there: whoever
stops playing on a gallery comes back at the foot of its ladder. Test worlds
have these places under Jump to.

## Riding

From level 5, Hollis's stable in Lanternrest trades a vesperwing, a
riding bird of this world, for 6
Feverleaf and 150 marks: four plumages, and a name of your choosing. Holding Y (or
Menu > Ride) calls it anywhere under the sky. It goes about one and a half times
as fast as walking, monsters let riders pass, and companions ride along. A blow,
a fight or fishing puts you back on your feet, and it won't come for five seconds
after a blow.

From level 12, Innis on the Saltlight Shore gets it to spread its wings again, for
5 Kite Feathers and 3 Drift Pearls. X then takes you up from the saddle and brings
you down again, over water, cliffs and trees, at three times walking speed. In the
air nothing can be fought, picked up or talked to, and nothing can hurt you. It
lands on the nearest ground you could also have walked to; a character that leaves
in mid-air is saved where it took off. The host checks all of it (`can_land` in `world.h`).

The lands grew in version 105 and again, to three times the width and height, in 106. A save says `at` from before 105, `in` from 105 and `on` since; `char_parse` moves the older two to the same spot of today's land, or into the town where that isn't solid ground.

Each place is a map of its own. On foot the road leads from one to the next. In the
air any point along a side that has a neighbour will do: the bird goes on over the
next place, still flying (`fly_across`). In third-person all five lands lie side by
side as they are flown over (`vista.h`), so the next ones can be seen beyond the
mountains, until a haze hides what is farther off (`haze_sheet` in `main.c`; on the ground a low mist, `mist_sheet`), so nothing
springs into view; only the way up to the snow goes through a cloud. A side with nothing
beyond it is an edge.

## Places

| | Levels | |
|---|---|---|
| Lanternrest | | the town |
| Goldenfen | 1 to 9 | marsh, river and mere |
| The Sunken Tollhouse | 8 to 12 | below the fen, the Toll Warden at its end |
| Harrowdown | 9 to 14 | open grass east of Goldenfen, Maud's camp, a mill, and the Harrow Giant among its stones |
| The Saltlight Shore | 11 to 15 | south of Harrowdown: a beach, a pier, a lighthouse, and fish that live nowhere else |
| Stillwick Fell | 12 to 15 | in the snow north of Harrowdown: a frozen lake, the second light, and the Creditor in the top circle |
| The Harrow Quarry | 11 to 15 | under Harrowdown: brass diggers nobody told to stop. The Night Foreman carries the key to the stair, the Quarrymaster waits below |
| The Singing Caves | 13 to 15 | under the Saltlight Shore: lakes in the dark. The stair down is under water while the tide is in (4 minutes of every 10); Old Lanternback is at the bottom |

Every land lies between mountains one can't see past, except the Fell, which lies on top of one: its edges are cliffs that fall into the mist. Roads are wide and nothing
small stands in the way. Buildings are as large outside as their rooms are to be inside.

Monsters stand in groups along the way, far apart, and keep off the roads (`place_mob` in `sim.h`).
One friend at most joins a fight you start, and none wander in while you are busy.

Waystones join them. The holder keeps them all running at once.

## Fishing, cooking and crafting

Three trades, each with its own level up to 20, the same whatever job is worn.
Menu > Fishing and crafts shows them, and the heaviest of every fish caught.

- **Fishing**: Pell sells a rod. Beside any water A casts; when the float goes
  under, A again, then hold A to reel and let go while the fish pulls. Thirteen fish,
  by water, by day or night, and by level. Bites come sooner in the rain.
- **Picking**: herbs, ore and timber lie at 160 places in the six maps and grow
  back a few minutes after someone takes them.
- **Making**: Orla's kitchen turns fish into meals that last 15 minutes; Bram's
  workshop makes draughts, a better rod, armour, and a weapon for each job that
  no shop sells. Three strokes on a moving mark: all three in the gold may give
  twice as much, or half the material back.

The host settles what bites as the line goes in, checks place, level and
material, and hands out the rest; the tug of war and the strokes are played on
each player's own device. Lines `trade` and `fish` in the character's file.

## Trading, and a bazaar

Two players standing next to each other can trade: A next to them in town, a tap
on them, or *Menu > Trade and bazaar*. Both choose up to eight kinds of things
and marks, see what the other gives, and nothing changes hands until both agree.
Any change takes back both yeses.

*Your bazaar* puts prices on things in your own bag, twelve kinds at most. A sign
over your head shows it, and others near you can look and buy, also while you
have put the device down. There is no server, so a bazaar is open only while you
and the buyer are in the same world with the game running. What you wear, the
first tool of each job and gifts from the story can't be given away.

A swap is saved on both devices step by step (`deal.h` says how), so goods are
never lost or doubled when a device, the network or the world's holder drops out
halfway. At worst they stay *held* until the two players meet again, in anybody's
world. `deal-test.c` tries that with thousands of accidents.

## Trying everything

"Try everything" on the first screen (or `brightguard --tour`) starts a test
world with a ready-made character: every job and skill, a full bag and a
vesperwing that flies. The menu then begins with "Jump to", which goes to any
place, story part or monster and changes the job, level, body, companions,
mount, hour and weather. "Next stop" walks through the whole game in fifteen
stops. Nobody can join it and nothing of it is written to disk, so your own
characters and your town stay as they are.

## Updates from inside the game

Brightguard updates itself, apart from Ember OS. When it starts it looks at this
repository's release `brightguard`; a newer version is downloaded while you play
and starts the next time. *Look for updates* on the first screen looks again and
offers *Start the new version* at once, with a line about what is new. Everyone
playing together needs the same version.

Nothing can be lost on the way:

- The program that came with Ember OS or was installed is never changed. It
  starts first and hands over to the newest version kept in
  `/roms/.ember/brightguard` (handhelds), `~/.local/share/brightguard` (Linux),
  `%LOCALAPPDATA%\Brightguard` or `~/Library/Application Support/Brightguard`.
- A download counts only when its size and SHA-256 match the published list and
  it has run on this very device (`--check`). Until then the old one plays on.
- A new version that fails to start twice is dropped, and not fetched again.
- Characters are kept elsewhere and are not touched.
- When Ember OS itself brings a newer game, that one is used.

It needs `curl`, which handhelds, Linux, macOS and Windows 10 and later have.
Android installs apps itself, so the game doesn't update itself there.

**To release a version**, raise `VW_BUILD` and write the news line in
`version.h`, and push. When every job of `.github/workflows/brightguard.yml` has
passed, it publishes the programs, and the list (`brightguard.manifest`) last.
`update-test.sh` goes through good, broken and crashing updates.
`BRIGHTGUARD_UPDATE_URL` and `BRIGHTGUARD_UPDATES` point a test elsewhere.

## Characters on disk

In `saves/brightguard` under the games folder when Ember is on the device (so
save sync and backups carry them), else `~/.config/brightguard`. (The game was called
Vesperwold at first; characters from then are moved over at the first start.) One text file
per character. A file name is that character's secret: don't publish one.

## Files

| | |
|---|---|
| `data.h` | jobs, actions, monsters, items, tasks |
| `world.h`, `lands.h` | the maps: town, fen and Tollhouse, and the three wide lands |
| `halls.h` | the dungeons past the Tollhouse: halls hewn out of the hill, a gate in the land above, stairs to another floor of the same zone, and what a stair wants: a key, or low tide. A new one is a zone after the last, a `make_…`, and its colours in `hall_look` (art.h) |
| `rooms.h` | inside the houses. All rooms lie in one zone, "Indoors", far enough apart never to see each other: a plan for each kind of house, who lives where, the doors both ways, and the furniture, box by box, for both views. Also the upstairs floors, the stairs, and the towers with their galleries |
| `towers.h` | the round rooms inside the towers, in third person |
| `folk.h` | the people at home: what they say as the story goes on, and their errands |
| `sights.h` | the twelve hidden places: where they are, the ground and houses there, what finding one pays. Found ones are a bit each in the save (`found`) and named on the map |
| `sim.h` | the world as its holder runs it |
| `net.h`, `client.h` | messages, finding worlds, taking over |
| `homes.h` | houses, from above and, piece by piece, in third person, by the same measures (`home_of`): a house is 17 by 11 tiles, a shop 21 by 13, the inn 27 by 15 |
| `trees.h` | the grown trees: broad ones, pines and willows, four of each |
| `faces.h`, `faces/` | the painted close-ups, built into the program, and the colours a player picked put on their skin and hair. A new painting goes through `faces/prepare.py`, a player's also through `faces/looks.py`, and gets a line in `faces.h`; whoever has none yet is drawn by `toon.h` |
| `doll.h`, `dollpaint.h`, `dolls.h`, `dolls/` | small figures made from a painted turnaround sheet (front, half right, side, half away, back) in place of the ones `hero.h` builds. `dolls/cut.py` cuts a sheet into a head, a body, arms and legs, and those follow the same poses, weapons and colours; each piece is a net of points stretched over its bones. A new sheet gets a few points on each border in `dolls/heroes.py` (`dolls/wire.py` follows the ink between them and fills in what arms and hair covered; needs scipy and scikit-image) and a line in `dolls.h` and in `dolls/all.h`; `dolls/sheets.py` then makes the files. All twelve heroes have one; whoever has none is built by `hero.h` |
| `film.h`, `films/` | heroes whose moves come from videos of the painted figure, so far the Cavalier man. `films/make.py` cuts the pictures out of the clips and writes one sheet and a table (where each picture stands, where the fist is, how the blade lies); `film.h` picks the picture for a pose and puts the hero's own weapon into the fist. What has no clip yet (running towards the viewer, riding, resting, fishing) stays with the jointed figure |
| `stand.h`, `folk/` | the people of the story as they stand about: whole figures from their painted turnaround sheets, in one piece, only breathing. `folk/cut.py` makes the files from a sheet; a new one gets a few lines in `folk/all.h` and its name in `STAND_SHEETS` (`dolls.h`) |
| `solid.h` | what stands about as a solid thing, in third person and in the fights: lamps, wells, tents, mills, boats, the Beacon. Each keeps its place and its front, sides and back while the camera goes round. Flat faces from one sheet of materials, sorted from far to near |
| `afar.h` | trees, bushes, stones and plants in third person: the very paintings of the top-down view, in four sizes on one sheet, so nothing changes its looks as one comes closer |
| `art.h` | the land, trees, icons and the larger landmarks. |
| `figure.h`, `hero.h`, `beast.h`, `wilds.h`, `steed.h` | the painter, and every pose of the six jobs, men and women, of seventeen monsters and of the vesperwing |
| `visage.h` | heads and faces: one sculpted head for each person, with nose, brow, cheeks, lips, jaw and beard in a single surface, and eyes, brows and lips painted over it |
| `puppet.h`, `stage.h` | paints poses when they are needed, off the drawing thread; blows, trails, spells and sparks |
| `lens.h`, `battle.h` | the battle view: a low camera behind the party with the map in perspective, hills or hall behind, the swirl, spirits for the strongest spells. Drawing only: positions and rules stay those of the map. Menu > Battle view turns it off |
| `land.h` | the third-person view (Menu > View), and what stands up from the map in it: mountains, cliffs, walls and houses. Drawing only; the ground is the top-down one. The camera comes closer, slowly, when a house or a cliff is behind you; close to a wall it also looks down more steeply; what still comes between turns to glass or is cut away. Hold L or R, drag, or use the right stick to turn; when frames take longer than 24 ms, in any view, less is drawn |
| `ground.h` | the ground, painted piece by piece around whoever walks on it, by helping threads. A land costs the same memory however large it is |
| `vista.h` | the lands as one world, seen from the air, and our own mountains from far off |
| `rise.h` | how high the mountains around and within each land are |
| `story.h`, `second.h` | the story: every line of every scene, and what has to happen before each |
| `craft.h` | what there is to catch, to pick up and to make; the host's side of it is in `sim.h` |
| `work.h` | fishing and the workbench as they are played, and the fishing log |
| `tour.h` | "Try everything", the test world: see above |
| `deal.h` | Goods changing hands between two devices: trades and bazaars |
| `market.h` | The windows for them |
| `version.h` | The version number and its line of news: raising it releases it |
| `support.h` | Support the game: the address of its maker's coffee page and the code for it |
| `update.h` | Updates from inside the game: see above |
| `tale.h` | plays the scenes: camera, words, and the mark over where the story goes on; also the close-ups of whoever talks, in scenes, shops and the character screen |
| `toon.h`, `toonface.h`, `toonwear.h` | those close-ups: cartoon characters drawn from curves with ink lines, cel shading, blinking eyes and moving lips. The pen; faces and hair; clothes, hats and who is who. They follow the same looks and job as the small figures |
| `life.h` | grass and small plants, light on the water, the shadows of clouds, weather, fireflies and butterflies. Drawing only: the plants come out of the map and the weather out of the clock (it can change every five minutes), so nothing is sent or saved. `BRIGHTGUARD_WEATHER` (0 clear, 1 wind, 2 rain, 3 mist) fixes the weather for tests |
| `synth.h` | the orchestra, the hall it plays in, and the noises of the fights |
| `music.h` | the score, written as notes and chords, and which piece plays when. Each piece has a `ceiling`: parts that would climb above it are played an octave lower, because constant high notes tire the ear. Out in the world the music rests for about a minute after every good minute (`with_rests`), with only `world_sounds`. Menu > Music volume: Full, Half, Low, Off |
| `main.c` | screens and controls |
| `app/` | the stand-alone apps; built by `.github/workflows/brightguard.yml` |

A change to `data.h`, `world.h` or a message makes older copies refuse to join.
`make -C games ember-brightguard` builds it for Ember.

## On a TV

The picture is 480 lines high and as wide as the screen (640 to 960), so on a
16:9 TV you see more of the world, not a stretched one. When the cable goes in
or out on an Ember handheld (`/run/ember-hdmi`), the game saves and starts
itself again on the other screen, in the same place with the same companions.
If others are in your world it waits for you to do so. `BRIGHTGUARD_TV` names
another file to watch, for tests.
