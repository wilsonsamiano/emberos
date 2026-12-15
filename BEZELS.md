# Bezels

A bezel is the picture round the game: the part of the screen the game doesn't
use. Ember can leave it black, fill it with a frame in your theme's colours, or
show artwork for the console or the game itself, like Batocera and Knulli do.

## Turning them on

- **Settings > Display > Bezels**: Off, Theme frame or Artwork. This is the
  default for every game. Handhelds, the Linux, Windows and Mac apps, Steam
  Deck/Bazzite (Flatpak) and Android's built-in player.
- **X on a game > Bezel**: LEFT/RIGHT picks one for this game. **A** uses this
  game's choice for every game of that console (pick "Default" first and press
  A to put the console back to the Settings choice).
- **Artwork** uses the game's own picture, else its console's, else the theme
  frame.

## Getting artwork

**Settings > Display > Download bezels** fetches pictures from
[The Bezel Project](https://github.com/thebezelproject) for the consoles and
games on your card (Wi-Fi needed on a handheld): one picture per console, and
one per game when they have it. Arcade games (FBNeo, MAME, Neo Geo) are found by
their rom set name, like `sf2.zip`. Running it again only fetches what's new.

They go in Ember's data folder (`/roms/.ember` on handhelds; on computers the
same folder as `boxart`):

```
bezels/snes.png                       every Super Nintendo game
bezels/snes/ActRaiser (USA).png       just this game (same name as the game file)
```

The folder names are Ember's console names (the first word of each line of
`systems.cfg`: `gb`, `gba`, `snes`, `md`, `psx`, `fbneo`...). Your own pictures
work too: any PNG (1920x1080 is usual) with a see-through hole in the middle
where the game goes. Batocera/Knulli and RetroArch overlay pictures work as
they are.

## Which screens get them

Ember fits the picture to the screen's height and puts the game in its hole. If
the hole would take (nearly) the whole width, the picture has no room to show,
so Ember shows the game as usual (or the theme frame, when that fits):

| Screen | 4:3 consoles (SNES, PS1...) | Game Boy / GBC | GBA |
|---|---|---|---|
| RG34XX, RG34XX-SP (720x480) | artwork (thin sides) | artwork | none: fills the screen |
| RG35XX Plus/H/SP/2024, RG40XX (640x480) | none: fills the screen | artwork | theme frame |
| CubeXX (720x720) | theme frame (above and below) | theme frame | theme frame |
| PC, TV (16:9) | artwork | artwork | artwork |

The RG28XX (its screen is turned sideways) gets none for now: not tried yet.

Not shown: in a window on a computer (Ember doesn't know its size in advance),
with Picture size > Stretch, for games run by their own emulator rather than
RetroArch (PS2, GameCube/Wii, Switch...), and for games Android sends to the
RetroArch app. With a bezel the game fills the hole, so "Whole pixels" picture
size doesn't apply to it.

## How it works

Before a game starts Ember makes one picture the size of the screen
(`/tmp/ember-bezel.png` on handhelds, beside RetroArch's settings on computers)
and tells RetroArch to show it as an overlay, with the game in a fixed
rectangle (custom viewport) where the hole is. Developer check:
`EMBER_BEZEL_SHOT=out.png EMBER_BEZEL_GAME="snes:/roms/snes/Game.sfc" EMBER_BEZEL_SIZE=720x480 ember`
saves the picture a game would get and prints where the game goes.

The Bezel Project's artwork belongs to its makers; Ember only downloads it to
your device when you ask.
