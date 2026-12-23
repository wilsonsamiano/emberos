# Vesperwold

A small 2D online role-playing world for up to six, with no server. Six jobs
that each level on their own and add their skills together, men and women to
play, parties, links and bursts, three places to explore and a beacon that every fight in the world helps to light.
It runs on Ember handhelds, Linux, Windows, macOS and Android, and everything
in it, the pictures and the music included, is made by the code in this folder.

## How it works without a server

One of the players' own devices holds the world.

- **Alone:** the same world runs inside the game. No network is used.
- **Together:** one player picks *Play, and let others join*. The others, on the
  same network, see that world in their list. Computers, tablets and handhelds
  can all hold it, and all mix. `ember-vesperwold --serve` (or `vesperwold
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
| Talk, fight, use an action | A | Enter | A |
| Last action again | X | C | X |
| Rest | Y | V | Rest |
| Stop, back | B | Esc | B |
| Menu | START | P | Menu |
| Chat | SELECT | Tab | Chat |
| Eight quick skills | Hold L2 or R2, then A, B, X or Y | 3 to 0 | The row at the bottom |
| Map, bag | R2, L2, a short press | 2, 1 | from the menu |

F11 switches full screen. Chat has ready-made phrases and an on-screen keyboard;
a real keyboard types straight in.

## Jobs and skills

Old Tam changes your job. Each job has its own level and weapon, and what any of
them has learned works in all of them. (A job you have never fought in teaches
nothing yet.) The other jobs also add a little HP, MP, attack, defence and magic.
The Actions menu has a page for each job; hold L2 or R2 there and press A, B, X
or Y to put a skill on that quick button.

## The story

Chapter One, "The Letter", has thirteen scenes and runs from level 1 to the Toll
Warden. Each character is at its own place in it, also in a friend's world. A
gold mark shows where it goes on, on the map too; Menu > Story has the next
step and the scenes seen so far. While a scene plays no monster comes after
you. One answer near the end is kept for later chapters. Everyone's own tasks
from Captain Ysolde go on beside it.

## Characters on disk

In `saves/vesperwold` under the games folder when Ember is on the device (so
save sync and backups carry them), else `~/.config/vesperwold`. One text file
per character. A file name is that character's secret: don't publish one.

## Files

| | |
|---|---|
| `data.h` | jobs, actions, monsters, items, tasks |
| `world.h` | the maps |
| `sim.h` | the world as its holder runs it |
| `net.h`, `client.h` | messages, finding worlds, taking over |
| `art.h` | the land, houses, trees and icons |
| `figure.h`, `hero.h`, `beast.h` | the painter, and every pose of the six jobs, men and women, and eight monsters |
| `puppet.h`, `stage.h` | paints poses when they are needed, off the drawing thread; blows, trails, spells and sparks |
| `lens.h`, `battle.h` | the battle view: a low camera behind the party with the map in perspective, hills or hall behind, the swirl, spirits for the strongest spells. Drawing only: positions and rules stay those of the map. Menu > Battle view turns it off |
| `land.h` | the walking view from behind you (Menu > Walking view), and what stands up from the map in it: cliffs, walls and houses. Drawing only. Hold L or R, drag, or use the right stick to turn; when frames take longer than 24 ms, in any view, less is drawn |
| `story.h` | the story: every line of every scene, and what has to happen before each |
| `tale.h` | plays the scenes: camera, close-ups, words, and the mark over where the story goes on |
| `life.h` | grass and small plants, light on the water, the shadows of clouds, weather, fireflies and butterflies. Drawing only: the plants come out of the map and the weather out of the clock (it can change every five minutes), so nothing is sent or saved. `VESPERWOLD_WEATHER` (0 clear, 1 wind, 2 rain, 3 mist) fixes the weather for tests |
| `synth.h` | the orchestra, the hall it plays in, and the noises of the fights |
| `music.h` | the score, written as notes and chords, and which piece plays when |
| `main.c` | screens and controls |
| `app/` | the stand-alone apps; built by `.github/workflows/vesperwold.yml` |

A change to `data.h`, `world.h` or a message makes older copies refuse to join.
`make -C games ember-vesperwold` builds it for Ember.

## On a TV

The picture is 480 lines high and as wide as the screen (640 to 960), so on a
16:9 TV you see more of the world, not a stretched one. When the cable goes in
or out on an Ember handheld (`/run/ember-hdmi`), the game saves and starts
itself again on the other screen, in the same place with the same companions.
If others are in your world it waits for you to do so. `VESPERWOLD_TV` names
another file to watch, for tests.
