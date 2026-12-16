# Making themes for Ember OS

The easiest way is the **Themes** tab of the companion app (Settings › Network ›
Companion app on the device, then open the address it shows). Pick colours, add
a wallpaper, a font, console pictures and a start-up sound, and watch a preview of
the launcher change as you go. **Save to the device and use it** switches the
device to the theme a second later.

Everything the app makes is a plain folder you can also write by hand.

## Where themes live

A theme is a folder in `themes` on the games card (`ROMS/themes`, or
*Games & files › Other › Themes* in the companion app):

```
themes/
  Midnight/
    theme.ini        the theme itself (below)
    wallpaper.jpg    anything the theme.ini points to
    font.ttf
    snes.png         console pictures, when icons = .
    boot.wav         a start-up sound, when sounds = .
```

A single file such as `themes/Midnight.ini` works too, with its pictures next to it.
RetroArch RGUI themes (`.cfg`) can be dropped into `themes` unchanged.

The device notices a new or changed theme within a second; no restart needed. To
share a theme, copy its folder.

## theme.ini

One `key = value` per line. Lines starting with `#` are comments. Every key is
optional: anything left out comes from the Ember theme.

```ini
name = Midnight

# colours: #rrggbb
background = #101018
panel = #1c1c2a
text = #f0f0f0
dim = #8a8aa0
accent = #ff5ca8
accent2 = #ffd166
highlight_text = #101018

# shape and style
style = Glass
roundness = 140

# pictures, font and sounds (paths are relative to this file)
wallpaper = wallpaper.jpg
wallpaper_dim = 40
font = font.ttf
icons = .
sounds = .
bootlogo = bootlogo.jpg
```

| Key | What it sets |
| --- | --- |
| `name` | The name shown in Settings › Display › Theme. Defaults to the folder or file name. A built-in theme's name (Ember, Ocean, Forest, Grape, Rose, Gold, Mono, Light) can't be reused. |
| `background` | The screen behind everything. |
| `panel` | Header, footer, tiles and boxes. |
| `text` | Normal text. |
| `dim` | Quieter text: subtitles, hints, values. Defaults to a mix of `text` and `background`. |
| `accent` | The highlight: the selected tile, row or button, and the line under the header. |
| `accent2` | A second colour for titles and notices. |
| `highlight_text` | Text drawn on top of `accent`. Leave it out and it is picked for you: dark on a light highlight, light on a dark one. |
| `style` | `Flat`, `Glass` (frosted panels that show the wallpaper blurred) or `Gloss` (a shine across the panels). Choosing the theme on the device switches to this style; Settings › Display › Style can still change it afterwards. Leave it out to keep whatever style is set. |
| `roundness` | Corner roundness in percent: `100` as designed, `0` square, up to `300`. |
| `wallpaper` | A picture behind the launcher, best at 720×480 (PNG or JPEG). |
| `wallpaper_dim` | `0`–`100`: how much of `background` is laid over the wallpaper so text stays readable (default 40). |
| `font` | A `.ttf` or `.otf` font used for all text. |
| `icons` | A folder of console pictures named after each console's folder: `snes.png`, `gba.png`, `psx.png`… `.` means the theme's own folder. Consoles without a picture keep the built-in one. Square PNGs of 128 pixels or more look best. |
| `sounds` | A folder of `.wav` files that replace the built-in sounds of the same name: `boot.wav` (start-up), `welcome.wav`, `alarm-beeps.wav`, `alarm-chime.wav`, `alarm-rise.wav`. `.` means the theme's own folder. |
| `bootlogo` | A picture shown while the device starts, when Settings › Display › Boot logo is set to *Theme*. Without it, the Ember OS name is shown over the wallpaper. |

The older key names `bg` (for `background`) and `on_accent` (for `highlight_text`)
also work.

## Tips

- Keep `text` readable on both `background` and `panel`. The companion app warns
  when a pair is hard to read.
- A busy wallpaper needs a higher `wallpaper_dim`, or the Glass style.
- Pixel-art wallpapers of 400 pixels wide or less are scaled up sharp, not blurred.
- Your own pictures for individual consoles can also go in `.ember/icons` on the
  card (`snes.png`…); those win over any theme's.

## Downloading themes (and free games)

**Settings › Library › Get themes & games** (also under Display) lists themes
you can download, and free homebrew games from
[Homebrew Hub](https://hh.gbdev.io) for Game Boy, Game Boy Color and Game Boy
Advance. LEFT/RIGHT switches between Themes and each console, A downloads (on a
theme you already have, A switches to it), X deletes it from the card again and
Y fetches the newest list. A theme lands in `themes/<name>`, a game in its
console's folder. It needs Wi-Fi on a handheld, and isn't in the Windows or
Android app yet.

The list is [content/content.cfg](content/content.cfg). Devices read the newest
copy of it from GitHub, so a theme added there shows up on every device without
a system update.

To add a theme to it:

1. Put its folder in `content/themes/<name>/` (`theme.ini` and the files it uses).
2. Add an entry to `THEMES` in `tools/gen-content-themes.py`, or write its
   `[theme:<name>]` section in `content/content.cfg` by hand:
   ```ini
   [theme:Midnight]
   title = Midnight
   by = Your name
   about = One line about it
   license = CC0
   base = https://raw.githubusercontent.com/wilsonsamiano/emberos/main/content/themes/Midnight/
   files = theme.ini wallpaper.jpg font.ttf
   preview = preview.png
   ```
3. `tools/content-theme-previews.sh` takes the preview pictures, and
   `tools/test-ember-get.sh` checks that every theme listed is there.

Only add what its maker lets anyone share. Single free games can be listed too,
as `[game:<console folder>:<name>]` with a `url` (and `sha256`); see the top of
content.cfg.
