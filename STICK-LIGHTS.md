# Stick lights

The RG40XX H, RG40XX V and RG CubeXX have RGB lights round their sticks
(the RG40XX V has one stick, so one ring). Ember lights them from
**Settings > Controls > Stick lights**. On every other handheld the row says
"None on this handheld".

| Setting | Choices |
|---|---|
| Lights | Off, One colour, Player's colour (Who's playing), Theme colour, Battery level (green, yellow, red), Rainbow, Rainbow with every light its own colour |
| Colour | 12 colours, for "One colour" |
| Effect | Steady or Breathe |
| Speed | Slow, Medium, Fast (breathing and rainbow) |
| Brightness | 10% to 100% |
| Low battery | Flash red at the low battery warning level, whatever the lights show |
| While charging | Breathe in the battery's colour on the charger, steady green when full |
| In games | On, or dark while a game runs |

The lights go dark while the handheld sleeps and when it turns off.

## How it works

- `ember-lights` (rootfs-overlay/usr/bin) talks to the lights' own chip over
  the serial port uart5 (`5001400.serial`, 115200 8N1) after powering it with
  the `rgb:kbd_backlight` GPIO from the device tree. A frame is
  `mode, brightness, payload, checksum` (checksum = sum of the rest & 255):
  mode 1 steady (16 x R G B, right stick first), 2/3/4 breathe fast, medium,
  slow (16 x R G B), 5/6 rainbow (1 1 speed). The chip runs the effects
  itself. This is how muOS and the NextUI H700 port drive it.
- `/etc/init.d/S23lights` starts `ember-lights watch`, which looks at the
  battery, charger, player, theme and game every 3 seconds and writes to the
  chip only when what it shows changes.
- `ember-hwd` runs `ember-lights sleep` before the device sleeps and
  `ember-lights wake` after.
- Settings are files in `/roms/.ember/lights/` (mode, color, effect, speed,
  bright, lowbat, charging, ingame); the launcher writes the theme's colour
  to `theme_rgb`.

## Not checked on a device yet

- That the serial port and the GPIO come up on Ember's kernel as expected.
  Try: `ember-lights has && ember-lights show 255 0 0` should light both
  sticks red for 4 seconds.
- Which way round the two sticks are on the H and CubeXX (only matters if a
  "per stick" colour is added later).
- Rainbow speed: the byte's direction is a guess (lower = faster).
